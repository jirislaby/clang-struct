// SQL: SELECT group_concat(type || ':' || name || ':' || nameKind, ' ') || ' members=' || (SELECT count(*) FROM member) || ' uses=' || (SELECT count(*) FROM use) FROM (SELECT * FROM struct ORDER BY id);
// EXPECT: ^s:foo_t:typedef u:var:decl s:S:tag s:ctrl:decl s:ptr:decl s:arr:decl s:first:decl s:<anonymous>:none members=13 uses=0$

typedef struct {
	int a;
} foo_t;

union {
	int b;
} var;

struct S {
	struct {
		int c;
	} ctrl;
	struct {
		int d;
	} *ptr;
	struct {
		int e;
	} arr[2][3];
	struct {
		int f;
	} first, second;
	struct {
		int g;
	};
};

typedef struct {
	int z;
} *zp_t;
zp_t q;

// the unnamed records without a declarator are skipped, with the nested ones
int x = sizeof(struct { int h; });
int y = sizeof(struct { struct { int i; }; int j; });

int fun(void *p)
{
	return ((struct { int k; } *)p)->k;
}
