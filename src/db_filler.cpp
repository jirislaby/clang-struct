// SPDX-License-Identifier: GPL-2.0-only

#include <csignal>
#include <cxxopts.hpp>
#include <iostream>
#include <unordered_set>

#include <fcntl.h>
#include <unistd.h>

//#include <sys/socket.h>
//#include <sys/un.h>
#include <sys/stat.h>

#include <sl/helpers/Color.h>
#include <sl/helpers/Exception.h>

#include "server.h"
#include "sqlconn.h"

using namespace ClangStruct;

using Clr = SlHelpers::Color;
using RunEx = SlHelpers::RuntimeException;

namespace {

volatile std::sig_atomic_t stop;

Server server;
SQLConn sqlConn;

void sig(int sig)
{
	stop = true;
	server.close();
	if (sig == SIGABRT)
		_exit(EXIT_FAILURE);
}

void handledMain(int argc, char **argv)
{
	signal(SIGABRT, sig);
	signal(SIGINT, sig);
	signal(SIGTERM, sig);

	bool autocommit = false;
	cxxopts::Options options { argv[0], "Fill in structs.db" };
	options.add_options()
		("h,help", "Print this help message")
		("a,autocommit", "Autocommit instead of transactions",
		 cxxopts::value(autocommit)->default_value("false"))
		("u,unlink", "Unlink the queue before any other work")
	;

	try {
		const auto opts = options.parse(argc, argv);
		if (opts.contains("help")) {
			std::cout << options.help();
			return;
		}
		if (opts.contains("unlink"))
			server.unlink();
	} catch (const cxxopts::exceptions::parsing &e) {
		Clr(std::cerr, Clr::RED) << "arguments error: " << e.what();
		std::cerr << options.help();
		RunEx("").raise();
	}

	server.open();

	if (!sqlConn.open())
		RunEx(sqlConn.lastError()).raise();

	if (!autocommit && !sqlConn.begin())
		RunEx(sqlConn.lastError()).raise();

	Message<std::string_view> msg;
	std::unordered_set<size_t> seen;
	bool should_commit = false;

	while (true) {
		auto msgStr = server.read();
		if (stop || !msgStr)
			break;

		if (msgStr->empty()) {
			if (should_commit) {
				std::cerr << "commiting\n";
				if (!sqlConn.end() || !sqlConn.begin())
					RunEx("SQL commit failed").raise();
				should_commit = false;
			}
			continue;
		}

		if (!Batch::forEach(*msgStr, [&msg, &seen](std::string_view msgStr) {
				// structs, members, and uses from headers are sent by
				// every TU including them; skip the exact duplicates
				// cheaply instead of failing on UNIQUE in the DB
				if (!seen.insert(std::hash<std::string_view>{}(msgStr)).second)
					return;
				msg.deserialize(msgStr);
				sqlConn.handleMessage(msg);
			}))
			std::cerr << "malformed batch of size " << msgStr->length() << "\n";

		should_commit = !autocommit;
	}

	if (!autocommit) {
		std::cerr << "commiting\n";
		if (!sqlConn.end())
			RunEx("SQL commit failed").raise();
	}
	sqlConn.exec("VACUUM;");
	// without the statistics, SQLite would not use the struct_name index for
	// the frontend's default order and would sort all the members instead
	sqlConn.exec("ANALYZE;");
	std::cerr << "bye\n";
}

} // namespace

int main(int argc, char **argv)
{
	try {
		handledMain(argc, argv);
		return 0;
	} catch (const std::runtime_error &e) {
		Clr(std::cerr, Clr::RED) << e.what();
		return EXIT_FAILURE;
	}
}
