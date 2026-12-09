// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Compiles and runs scripts in the headless target: FUA's script library as container 0, each test's files as a container after it.
#pragma once

#include <string>
#include <utility>
#include <vector>

namespace zs_harness
{
	typedef std::vector<std::pair<std::string, std::string>> Files;

	// [rc4l] Registers the engine's classes, once per process as the engine does at startup.
	void RegisterClasses();

	// [rc4l] Registers the classes, compiles FUA's library and builds it, once per process; false when the library does not compile.
	bool Start();

	// [rc4l] The files of a directory on disk, named by their paths inside it, for a test that compiles a trial.
	Files ReadDirectory(const std::string &dir);

	// [rc4l] Restarts as the engine does, freeing every load and class, then loads the library and each named set of files as a mod after it, its functions left for BuildLoadedScripts when build is false; false when the library fails.
	bool Reload(const std::vector<std::pair<std::string, Files>> &mods, bool build = true);

	// [rc4l] Adds the files as the next container and compiles the named root lumps among them in order, then builds; returns the errors.
	int Compile(const Files &files, const std::vector<std::string> &roots);

	// [rc4l] Adds the files to the library's container, where native declarations are allowed, and compiles the named roots; for tests of engine fields.
	int CompileInLibrary(const Files &files, const std::vector<std::string> &roots);

	// [rc4l] Parses one file after every container the harness holds without compiling it; false when the parser rejects it.
	bool Parse(const std::string &text);
	// [rc4l] Adds the files as the next container and parses the root lump among them without compiling, giving the symbol dump of what it declares; false when it does not parse.
	bool DumpSymbols(const Files &files, const std::string &root, std::string &dump);

	// [rc4l] Calls a static script function that takes nothing and returns nothing; false when there is no such function or the VM aborts, whose message goes to the output.
	bool CallStatic(const char *cls, const char *func);
}
