// SPDX-License-Identifier: GPL-2.0-only

#include <filesystem>
#include <map>
#include <optional>
#include <set>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "clang/AST/ASTConsumer.h"
#include "clang/AST/RecursiveASTVisitor.h"
#include "clang/Frontend/CompilerInstance.h"
#include "clang/Frontend/FrontendPluginRegistry.h"

#include "../Message.h"

#ifdef STANDALONE
#include "../sqlconn.h"
#else
#include <fcntl.h>
#include <mqueue.h>

#include <sys/stat.h>
#endif

using namespace clang;
using namespace ClangStruct;
using Msg = Message<std::string>;

class Connection {
public:
	Connection() {}

	virtual int open() = 0;
	virtual void write(const Msg &msg) = 0;
};

#ifdef STANDALONE
class SQLConnection : public Connection {
public:
	SQLConnection(std::filesystem::path dbFile) : Connection(), dbFile(std::move(dbFile)) {}

	virtual int open();
	virtual void write(const Msg &msg);

private:
	std::filesystem::path dbFile;
	SQLConn sql;
	// one transaction per TU, committed on destruction (before sql)
	std::optional<SlSqlite::AutoTransaction> trans;
};
#else
class MQConnection : public Connection {
public:
	MQConnection() : Connection() {}
	~MQConnection();

	virtual int open();
	virtual void write(const Msg &msg);

private:
	void flush();

	mqd_t mq = -1;
	size_t msgSize = 0;
	std::string batch;
};
#endif

namespace {
/*
 * A single pass over the AST. RecursiveASTVisitor visits parents before
 * children (pre-order), so the Visit*() methods of the expressions
 * surrounding a MemberExpr record how the member is accessed (into
 * 'accesses') before VisitMemberExpr() of that member is called.
 */
class StructVisitor : public RecursiveASTVisitor<StructVisitor> {
public:
	StructVisitor(SourceManager &SM, Connection &conn,
		      const std::filesystem::path &basePath) :
		SM(SM), conn(conn), basePath(basePath) { }

	bool VisitRecordDecl(RecordDecl *RD);
	bool VisitImplicitCastExpr(ImplicitCastExpr *ICE);
	bool VisitBinaryOperator(BinaryOperator *BO);
	bool VisitUnaryOperator(UnaryOperator *UO);
	bool VisitMemberExpr(MemberExpr *ME);
	bool VisitOffsetOfExpr(OffsetOfExpr *OOE);
	bool VisitInitListExpr(InitListExpr *ILE);

	void flushUses();
private:
	enum class Access {
		Unknown = -1,
		Store = 0,
		Load = 1,
	};

	void bindLoc(Msg &msg, const SourceRange &SR);
	SourceRange getMemberRange(const SourceRange &SR, const SourceLocation &RDLoc);
	const std::string &getSrc(const SourceLocation &SLOC);
	void addSrc(Msg &msg, const std::string &src);

	void setAccess(const Expr *E, Access access);
	struct Use {
		const FieldDecl *FD;
		SourceRange SR;
		Access access;
		bool implicit;
	};
	using UseKey = std::tuple<const FieldDecl *, std::string, unsigned, unsigned>;

	static Access mergeAccess(Access a, Access b);
	void handleUse(const SourceRange &SR, const FieldDecl *FD, Access access,
		       bool implicit);
	void writeUse(const Use &use);
	void handleRD(const RecordDecl *RD);
	void handleILE(const InitListExpr *ILE, SourceRange fallbackSR);
	void handleInit(const FieldDecl *FD, const Expr *init,
			const SourceRange &fallbackSR);

	static std::string getNDName(const NamedDecl *ND);
	struct RDName {
		std::string name;
		// see getRDName()
		const char *kind;
	};
	const RDName &getRDName(const RecordDecl *RD);
	static RDName computeRDName(const RecordDecl *RD);
	static const DeclaratorDecl *getDeclaratorOf(const RecordDecl *RD);
	bool isSkipped(const RecordDecl *RD);
	static const char *getRDType(const RecordDecl *RD);
	static unsigned getRDOrdinal(const RecordDecl *RD);
	const std::string &getRDKey(const RecordDecl *RD);

	SourceManager &SM;

	Connection &conn;
	const std::filesystem::path &basePath;
	std::unordered_map<const MemberExpr *, Access> accesses;
	std::unordered_set<const InitListExpr *> visitedILEs;
	std::set<std::string> sources;
	std::unordered_map<const char *, std::string> srcCache;
	std::unordered_map<const RecordDecl *, std::string> keyCache;
	std::unordered_map<const RecordDecl *, RDName> nameCache;
	std::unordered_map<std::string, unsigned> topKeyCount;
	std::vector<Use> uses;
	std::map<UseKey, size_t> usesIdx;
};

}

#ifdef STANDALONE
int SQLConnection::open()
{
	if (!sql.open(dbFile)) {
		llvm::errs() << "cannot open db: " << sql.lastError() << '\n';
		return -1;
	}

	trans.emplace(sql, SlSqlite::TransactionType::IMMEDIATE);
	if (!*trans) {
		llvm::errs() << "cannot begin transaction: " << sql.lastError() << '\n';
		return -1;
	}

	return 0;
}

void SQLConnection::write(const Msg &msg)
{
	sql.handleMessage(msg);
}

#else
MQConnection::~MQConnection()
{
	if (mq >= 0) {
		flush();
		mq_close(mq);
	}
}

int MQConnection::open()
{
	mq = mq_open("/db_filler", O_WRONLY,  0600, NULL);
	if (mq < 0) {
		llvm::errs() << "cannot open msg queue: " << strerror(errno) << "\n";
		return -1;
	}

	mq_attr attr;
	if (mq_getattr(mq, &attr) < 0) {
		llvm::errs() << "cannot get msg queue attrs: " << strerror(errno) << "\n";
		return -1;
	}
	msgSize = attr.mq_msgsize;
	batch.reserve(msgSize);

	return 0;
}

void MQConnection::flush()
{
	if (batch.empty())
		return;

	if (mq_send(mq, batch.c_str(), batch.length(), 0) < 0)
		llvm::errs() << "mq_send: " << strerror(errno) << "\n";

	batch.clear();
}

void MQConnection::write(const Msg &msg)
{
	auto msgStr = msg.serialize();
	auto needed = Batch::overhead() + msgStr.length();

	if (needed > msgSize) {
		llvm::errs() << "message too long (" << needed << " > " << msgSize << ")\n";
		return;
	}

	if (batch.length() + needed > msgSize)
		flush();

	Batch::append(batch, msgStr);
}
#endif
void StructVisitor::bindLoc(Msg &msg, const SourceRange &SR)
{
	msg.add("begLine", SM.getPresumedLineNumber(SR.getBegin()));
	msg.add("begCol", SM.getPresumedColumnNumber(SR.getBegin()));
	msg.add("endLine", SM.getPresumedLineNumber(SR.getEnd()));
	msg.add("endCol", SM.getPresumedColumnNumber(SR.getEnd()));
}

/*
 * Members written in a macro argument (as in struct_group(name, MEMBERS))
 * would all get the location of the macro expansion. Use the location
 * where they are spelled in the file instead, provided it is sane: in the
 * file of the record and not reversed.
 */
SourceRange StructVisitor::getMemberRange(const SourceRange &SR,
					  const SourceLocation &RDLoc)
{
	if (!SR.getBegin().isMacroID() && !SR.getEnd().isMacroID())
		return SR;

	auto beg = SM.getFileLoc(SR.getBegin());
	auto end = SM.getFileLoc(SR.getEnd());
	auto RDFile = SM.getFileID(SM.getFileLoc(RDLoc));

	if (SM.getFileID(beg) != RDFile || SM.getFileID(end) != RDFile ||
	    SM.isBeforeInTranslationUnit(end, beg))
		return SR;

	return { beg, end };
}

const std::string &StructVisitor::getSrc(const SourceLocation &SLOC)
{
	auto src = SM.getPresumedLoc(SLOC).getFilename();
	// the filename pointers are stable for the whole TU
	auto [it, inserted] = srcCache.try_emplace(src);
	if (!inserted)
		return it->second;

	std::filesystem::path p(src);

	p = p.lexically_normal();

	if (!basePath.empty()) {
		auto rel = p.lexically_relative(basePath);
		if (!rel.empty())
			p = std::move(rel);
	}

	return it->second = p.string();
}

void StructVisitor::addSrc(Msg &msg, const std::string &src)
{
	if (!sources.insert(src).second)
		return;

	msg.renew(Msg::KIND::SOURCE);

	msg.add("src", src);
	conn.write(msg);
}

StructVisitor::Access StructVisitor::mergeAccess(Access a, Access b)
{
	if (a == Access::Store || b == Access::Store)
		return Access::Store;
	if (a == Access::Load || b == Access::Load)
		return Access::Load;
	return Access::Unknown;
}

/*
 * All member expressions coming from one macro expansion share the same
 * (presumed) location, but the DB stores only one use per location. E.g.
 * swap(a->x, b) expands to typeof(a->x), a load, and a store of a->x. So
 * collect the uses per location here and merge them: store wins over load
 * which wins over unknown, explicit wins over implicit.
 */
void StructVisitor::handleUse(const SourceRange &SR, const FieldDecl *FD,
			      Access access, bool implicit)
{
	auto beg = SR.getBegin();
	UseKey key { FD, getSrc(beg), SM.getPresumedLineNumber(beg),
		SM.getPresumedColumnNumber(beg) };

	auto [it, inserted] = usesIdx.try_emplace(std::move(key), uses.size());
	if (inserted) {
		uses.push_back({ FD, SR, access, implicit });
		return;
	}

	auto &use = uses[it->second];
	use.access = mergeAccess(use.access, access);
	use.implicit &= implicit;
}

void StructVisitor::flushUses()
{
	for (const auto &use : uses)
		writeUse(use);
	uses.clear();
	usesIdx.clear();
}

void StructVisitor::writeUse(const Use &use)
{
	const auto &[FD, SR, access, implicit] = use;
	auto RD = FD->getParent()->getDefinition();
	if (isSkipped(RD))
		return;

	const auto &useSrc = getSrc(SR.getBegin());
	Msg msg;

	addSrc(msg, useSrc);

	msg.renew(Msg::KIND::USE);
	msg.add("strKey", getRDKey(RD));
	msg.add("memIdx", FD->getFieldIndex());
	msg.add("use_src", useSrc);
	if (access == Access::Unknown)
		msg.add("load");
	else
		msg.add("load", static_cast<int>(access));
	msg.add("implicit", implicit);

	bindLoc(msg, SR);

	conn.write(msg);
}

void StructVisitor::setAccess(const Expr *E, Access access)
{
	E = E->IgnoreParens();

	// look through *(T *)&x, as in READ_ONCE() and WRITE_ONCE()
	while (auto deref = llvm::dyn_cast<UnaryOperator>(E)) {
		if (deref->getOpcode() != UO_Deref)
			break;
		auto addrOf = llvm::dyn_cast<UnaryOperator>(deref->getSubExpr()->IgnoreParenCasts());
		if (!addrOf || addrOf->getOpcode() != UO_AddrOf)
			break;
		E = addrOf->getSubExpr()->IgnoreParens();
	}

	if (auto ME = llvm::dyn_cast<MemberExpr>(E))
		accesses[ME] = access;
}

bool StructVisitor::VisitImplicitCastExpr(ImplicitCastExpr *ICE)
{
	// this is what a load is in clang
	if (ICE->getCastKind() == CK_LValueToRValue)
		setAccess(ICE->getSubExpr(), Access::Load);

	return true;
}

bool StructVisitor::VisitBinaryOperator(BinaryOperator *BO)
{
	// including compound assignments (+=, ...)
	if (BO->isAssignmentOp())
		setAccess(BO->getLHS(), Access::Store);

	return true;
}

bool StructVisitor::VisitUnaryOperator(UnaryOperator *UO)
{
	if (UO->isIncrementDecrementOp())
		setAccess(UO->getSubExpr(), Access::Store);

	return true;
}

bool StructVisitor::VisitMemberExpr(MemberExpr *ME)
{
	Access access = Access::Unknown;
	if (auto it = accesses.find(ME); it != accesses.end()) {
		access = it->second;
		accesses.erase(it);
	}

	auto FD = llvm::dyn_cast<FieldDecl>(ME->getMemberDecl());
	if (!FD)
		return true;

	// the implicit 'x.<anonymous>' in 'x.member_of_anonymous_struct'
	if (FD->isAnonymousStructOrUnion())
		return true;

	handleUse(ME->getSourceRange(), FD, access, false);

	return true;
}

bool StructVisitor::VisitOffsetOfExpr(OffsetOfExpr *OOE)
{
	// offsetof() and hence container_of()
	for (unsigned i = 0; i < OOE->getNumComponents(); i++) {
		const auto &comp = OOE->getComponent(i);
		if (comp.getKind() != OffsetOfNode::Field)
			continue;

		auto FD = comp.getField();
		if (FD->isAnonymousStructOrUnion())
			continue;

		handleUse(comp.getSourceRange(), FD, Access::Unknown, false);
	}

	return true;
}

std::string StructVisitor::getNDName(const NamedDecl *ND)
{
	if (!ND->getIdentifier())
		return "<unnamed>";

	return ND->getNameAsString();
}

/*
 * The name of the record and where it comes from: the tag, a typedef, a
 * declarator, or nowhere (<anonymous>, <unnamed>).
 */
const StructVisitor::RDName &StructVisitor::getRDName(const RecordDecl *RD)
{
	auto [it, inserted] = nameCache.try_emplace(RD);
	if (inserted)
		it->second = computeRDName(RD);
	return it->second;
}

StructVisitor::RDName StructVisitor::computeRDName(const RecordDecl *RD)
{
	if (RD->isAnonymousStructOrUnion())
		return { "<anonymous>", "none" };

	if (RD->getIdentifier())
		return { RD->getNameAsString(), "tag" };

	// typedef struct { ... } foo_t;
	if (auto TD = RD->getTypedefNameForAnonDecl())
		return { TD->getNameAsString(), "typedef" };

	// struct { ... } foo; (or *foo, foo[N], ...)
	if (auto DD = getDeclaratorOf(RD))
		return { DD->getNameAsString(), "decl" };

	return { "<unnamed>", "none" };
}

/*
 * The field or variable declared using the unnamed record \p RD as its type
 * (possibly through pointers and arrays), as in struct { ... } foo;. The
 * (first) declarator of a declaration immediately follows the record in its
 * context. Look no further: e.g. in typedef struct { ... } *foo_p; foo_p x;,
 * x is not a declarator of the record.
 */
const DeclaratorDecl *StructVisitor::getDeclaratorOf(const RecordDecl *RD)
{
	auto DD = llvm::dyn_cast_or_null<DeclaratorDecl>(RD->getNextDeclInContext());
	if (!DD || (!llvm::isa<FieldDecl>(DD) && !llvm::isa<VarDecl>(DD)) ||
	    !DD->getIdentifier())
		return nullptr;

	auto T = DD->getType().getTypePtr();
	for (;;) {
		if (auto AT = T->getAsArrayTypeUnsafe())
			T = AT->getElementType().getTypePtr();
		else if (T->isPointerType())
			T = T->getPointeeType().getTypePtr();
		else
			break;
	}

	auto TRD = T->getAsRecordDecl();
	if (TRD && TRD->getCanonicalDecl() == RD->getCanonicalDecl())
		return DD;

	return nullptr;
}

/*
 * Records not worth storing, and everything nested in them:
 * - sizeof(struct { _Static_assert(...); }) as in BUILD_BUG_ON_ZERO(),
 *   tens of thousands in the kernel.
 * - Unnamed records without a declarator (nor typedef) not being anonymous
 *   members either, as __alignof__(struct { type b; }) in tracepoints'
 *   ALIGN_STRUCTFIELD(). ~14k in v7.3, none of their members used.
 */
bool StructVisitor::isSkipped(const RecordDecl *RD)
{
	if (!RD->getIdentifier()) {
		if (RD->field_empty())
			return true;
		if (!RD->isAnonymousStructOrUnion() &&
		    std::string_view(getRDName(RD).kind) == "none")
			return true;
	}

	if (auto PRD = llvm::dyn_cast<RecordDecl>(RD->getLexicalParent()))
		return isSkipped(PRD);

	return false;
}

const char *StructVisitor::getRDType(const RecordDecl *RD)
{
	if (RD->isStruct())
		return "s";
	if (RD->isUnion())
		return "u";
	return nullptr;
}

/*
 * The index of the record among the records defined in its (lexical)
 * parent record.
 */
unsigned StructVisitor::getRDOrdinal(const RecordDecl *RD)
{
	auto PRD = llvm::cast<RecordDecl>(RD->getLexicalParent());
	unsigned ordinal = 0;

	for (const auto *D : PRD->decls()) {
		auto child = llvm::dyn_cast<RecordDecl>(D);
		if (!child || !child->isThisDeclarationADefinition())
			continue;
		if (child == RD)
			break;
		ordinal++;
	}

	return ordinal;
}

/*
 * A key identifying the record across TUs. Locations are ambiguous for
 * records coming from one macro expansion (e.g. struct_group()) as they
 * all share the location of the expansion. So only a top-level record is
 * keyed by its location (plus type and name, and a counter in the rare case
 * of a clash), a nested record is keyed by its parent and its position in
 * there.
 */
const std::string &StructVisitor::getRDKey(const RecordDecl *RD)
{
	if (auto it = keyCache.find(RD); it != keyCache.end())
		return it->second;

	std::string key;
	if (llvm::isa<RecordDecl>(RD->getLexicalParent())) {
		auto PRD = llvm::cast<RecordDecl>(RD->getLexicalParent());
		key = getRDKey(PRD) + '/' + std::to_string(getRDOrdinal(RD));
	} else {
		auto loc = RD->getBeginLoc();
		auto type = getRDType(RD);
		key = getSrc(loc) + ':' +
			std::to_string(SM.getPresumedLineNumber(loc)) + ':' +
			std::to_string(SM.getPresumedColumnNumber(loc)) + ':' +
			(type ? type : "?") + ':' + getRDName(RD).name;
		if (auto cnt = topKeyCount[key]++)
			key += '#' + std::to_string(cnt);
	}

	return keyCache[RD] = std::move(key);
}

void StructVisitor::handleRD(const RecordDecl *RD)
{
	//RD->dumpColor();

	auto RDSR = RD->getSourceRange();
	const auto &[name, nameKind] = getRDName(RD);
	const auto &src = getSrc(RDSR.getBegin());
	Msg msg;

	addSrc(msg, src);

	msg.renew(Msg::KIND::STRUCT);
	msg.add("name", name);

	auto type = getRDType(RD);
	if (!type) {
		llvm::errs() << src << ": unknown RD type:\n";
		RD->dumpColor();
		return;
	}

	std::stringstream ss;
	bool cont = false;
	bool packed = false;
	for (const auto &f : RD->attrs()) {
		// implicit attrs don't have names
		// so VisibilityAttr do not
		if (!f->getAttrName()) {
			if (!f->isImplicit() && !llvm::isa<VisibilityAttr>(f)) {
				llvm::errs() << src << ": unnamed attribute: ";
				f->printPretty(llvm::errs(), RD->getASTContext().getPrintingPolicy());
				llvm::errs() << " in:\n";
				RD->dumpColor();
			}
			continue;
		}
		if (cont)
			ss << "|";
		auto attr = f->getNormalizedFullName();
		if (attr == "packed")
			packed = true;
		ss << attr;
		cont = true;
	}

	const auto &key = getRDKey(RD);
	msg.add("key", key);
	msg.add("type", std::string(type));
	msg.add("nameKind", std::string(nameKind));
	msg.add("attrs", ss.str());
	msg.add("packed", packed);
	msg.add("inMacro", RDSR.getBegin().isMacroID());
	msg.add("src", src);
	bindLoc(msg, RDSR);

	// the parent was visited (and stored) before, see StructVisitor
	if (auto PRD = llvm::dyn_cast<RecordDecl>(RD->getLexicalParent()))
		msg.add("parKey", getRDKey(PRD));
	else // sqlite3_reset() keeps the bindings, so clear it explicitly
		msg.add("parKey");

	conn.write(msg);

	for (const auto &f : RD->fields()) {
		//f->dumpColor();
		/*llvm::errs() << __func__ << ": " << RD->getNameAsString() <<
				"." << f->getNameAsString() << "\n";*/
		auto SR = getMemberRange(f->getSourceRange(), RDSR.getBegin());
		msg.renew(Msg::KIND::MEMBER);
		msg.add("name", getNDName(f));
		msg.add("idx", f->getFieldIndex());
		msg.add("strKey", key);

		bindLoc(msg, SR);
		conn.write(msg);
	}
}

bool StructVisitor::VisitRecordDecl(RecordDecl *RD)
{
	if (!RD->isThisDeclarationADefinition())
		return true;

	if (isSkipped(RD))
		return true;

	handleRD(RD);

	return true;
}

void StructVisitor::handleInit(const FieldDecl *FD, const Expr *init,
			       const SourceRange &fallbackSR)
{
	SourceRange SR;
	bool implicit = true;

	if (init) {
		SR = init->getSourceRange();
		implicit = llvm::isa<ImplicitValueInitExpr>(init);
	}

	// implicit initializers have invalid SR, so have nested ILEs with
	// elided braces
	if (SR.isInvalid())
		SR = fallbackSR;

	handleUse(SR, FD, Access::Store, implicit);

	if (!init)
		return;

	if (auto sub = llvm::dyn_cast<InitListExpr>(init))
		handleILE(sub, SR);
	else if (auto DIUE = llvm::dyn_cast<DesignatedInitUpdateExpr>(init))
		handleILE(DIUE->getUpdater(), SR);
}

/*
 * @ILE is in the semantic form, i.e. one init per field, ordered like the
 * fields, designators resolved, nested ILEs present even for elided braces.
 */
void StructVisitor::handleILE(const InitListExpr *ILE, SourceRange fallbackSR)
{
	if (!visitedILEs.insert(ILE).second)
		return;

	if (auto SR = ILE->getSourceRange(); SR.isValid())
		fallbackSR = SR;

	auto T = ILE->getType().getCanonicalType();
	if (auto RT = T->getAs<RecordType>()) {
		auto RD = RT->getDecl()->getDefinition();
		if (!RD)
			return;

		if (RD->isUnion()) {
			auto FD = ILE->getInitializedFieldInUnion();
			if (FD && ILE->getNumInits())
				handleInit(FD, ILE->getInit(0), fallbackSR);
			return;
		}

		for (auto FD : RD->fields()) {
			auto idx = FD->getFieldIndex();
			handleInit(FD, idx < ILE->getNumInits() ? ILE->getInit(idx) : nullptr,
				   fallbackSR);
		}
	} else if (T->isArrayType()) {
		for (auto init : ILE->inits()) {
			if (auto sub = llvm::dyn_cast_or_null<InitListExpr>(init))
				handleILE(sub, fallbackSR);
			else if (auto DIUE = llvm::dyn_cast_or_null<DesignatedInitUpdateExpr>(init))
				handleILE(DIUE->getUpdater(), fallbackSR);
		}
	}
	// other types (scalars, _Complex, vectors, ...) carry no member uses
}

bool StructVisitor::VisitInitListExpr(InitListExpr *ILE)
{
	// RecursiveASTVisitor visits only the syntactic form
	auto sem = ILE->isSemanticForm() ? ILE : ILE->getSemanticForm();
	if (sem)
		handleILE(sem, ILE->getSourceRange());

	return true;
}

namespace {

struct Options {
	std::filesystem::path basePath;
#ifdef STANDALONE
	std::filesystem::path dbFile { "structs.db" };
#endif
};

class StructConsumer : public ASTConsumer {
public:
	StructConsumer(const CompilerInstance &CI, Options opts) :
		CI(CI), opts(std::move(opts)) {}

	void HandleTranslationUnit(ASTContext &AC) override;
private:
	const CompilerInstance &CI;
	// a copy: the action is destroyed right after CreateASTConsumer()
	const Options opts;
};

/*
 * Runs after the main action (i.e. along with a normal compilation), so it
 * can be loaded directly into a build using -fplugin=clang-struct.so.
 */
class StructAction : public PluginASTAction {
protected:
	std::unique_ptr<ASTConsumer> CreateASTConsumer(CompilerInstance &CI,
						       llvm::StringRef) override {
		return std::make_unique<StructConsumer>(CI, opts);
	}

	bool ParseArgs(const CompilerInstance &CI,
		       const std::vector<std::string> &args) override;

	ActionType getActionType() override { return AddAfterMainAction; }
private:
	Options opts;
};

}

void StructConsumer::HandleTranslationUnit(ASTContext &AC)
{
	// the AST is incomplete
	if (CI.getDiagnostics().hasErrorOccurred())
		return;

	/*
	 * Generated by modpost for every module (__this_module, modversions)
	 * and compiled with KCFLAGS too. Not in compile_commands.json either.
	 */
	auto &SM = AC.getSourceManager();
	if (auto main = SM.getFileEntryRefForID(SM.getMainFileID());
	    main && main->getName().ends_with(".mod.c"))
		return;

#ifdef STANDALONE
	SQLConnection conn(opts.dbFile);
#else
	MQConnection conn;
#endif

	if (conn.open() < 0)
		return;

	StructVisitor V(SM, conn, opts.basePath);
	V.TraverseAST(AC);
	V.flushUses();
}

bool StructAction::ParseArgs(const CompilerInstance &CI,
			     const std::vector<std::string> &args)
{
	for (const auto &arg : args) {
		llvm::StringRef key, val;
		std::tie(key, val) = llvm::StringRef(arg).split('=');

		if (key == "basePath") {
			opts.basePath = val.str();
#ifdef STANDALONE
		} else if (key == "dbFile") {
			opts.dbFile = val.str();
#endif
		} else if (key == "rebuild") {
			// ignored: only changes the command line to force kbuild
			// to recompile everything (see run_commands --make)
		} else {
			auto &D = CI.getDiagnostics();
			D.Report(D.getCustomDiagID(DiagnosticsEngine::Error,
				"clang_struct: unknown argument '%0' (known: basePath=<dir>, "
				"rebuild=<any>"
#ifdef STANDALONE
				", dbFile=<file>"
#endif
				")")) << arg;
			return false;
		}
	}

	return true;
}

static FrontendPluginRegistry::Add<StructAction>
X("clang_struct", "index structs, their members, and uses of the members");
