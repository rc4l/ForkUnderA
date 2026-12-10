// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/zscript/headless/harness.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "dobject.h"
#include "features/zscript/backend/codegen_doom.h"
#include "features/zscript/compat/filesystem.h"
#include "features/zscript/frontend/zcc_parser.h"
#include "features/zscript/headless/symboldump.h"
#include "features/zscript/interface/eval.h"
#include "features/zscript/interface/loader.h"
#include "features/zscript/vm/vm.h"

namespace
{
	struct Lump
	{
		int container;
		std::string name;
		std::string data;
	};

	// [rc4l] Every container's lumps in one list, a later lump of the same name hiding an earlier one as the engine's file system does.
	struct HarnessLumps : zs::LumpSource
	{
		std::vector<Lump> lumps;
		std::vector<std::string> containers;

		int FindFullName(const char *name) const override
		{
			for (int i = int(lumps.size()) - 1; i >= 0; i--)
			{
				if (stricmp(lumps[i].name.c_str(), name) == 0) return i;
			}
			return -1;
		}
		int Container(int lump) const override { return lumps[lump].container; }
		int Length(int lump) const override { return int(lumps[lump].data.size()); }
		void Read(int lump, void *dest) const override { memcpy(dest, lumps[lump].data.data(), lumps[lump].data.size()); }
		FString FullName(int lump) const override { return FString(lumps[lump].name.c_str()); }
		FString ContainerName(int container) const override { return FString(containers[container].c_str()); }

		// [rc4l] A load's containers: the library's and those Reload names, not every test's.
		std::vector<int> loading;
		std::vector<int> ScriptRoots() const override
		{
			std::vector<int> roots;
			for (int i = 0; i < int(lumps.size()); i++)
			{
				const int c = lumps[i].container;
				if ((c == 0 || std::find(loading.begin(), loading.end(), c) != loading.end()) && IsRoot(lumps[i].name)) roots.push_back(i);
			}
			return roots;
		}
		std::vector<int> LumpsNamed(const char *name) const override
		{
			std::vector<int> found;
			const size_t n = strlen(name);
			for (int i = 0; i < int(lumps.size()); i++)
			{
				const int c = lumps[i].container;
				const std::string &l = lumps[i].name;
				const bool named = l.find('/') == std::string::npos && strnicmp(l.c_str(), name, n) == 0 && (l.size() == n || l[n] == '.');
				if (named && (c == 0 || std::find(loading.begin(), loading.end(), c) != loading.end())) found.push_back(i);
			}
			return found;
		}
		static bool IsRoot(const std::string &name)
		{
			return name.find('/') == std::string::npos && strnicmp(name.c_str(), "zscript", 7) == 0 && (name.size() == 7 || name[7] == '.');
		}

		int Add(const std::string &containerName, const zs_harness::Files &files)
		{
			const int container = int(containers.size());
			containers.push_back(containerName);
			return AddTo(container, files);
		}
		int AddTo(int container, const zs_harness::Files &files)
		{
			for (const auto &f : files) lumps.push_back({ container, f.first, f.second });
			return container;
		}
	};

	HarnessLumps &Lumps()
	{
		static HarnessLumps lumps;
		return lumps;
	}

	// [rc4l] The lump of that name in the container, or -1.
	int RootLump(int container, const std::string &root)
	{
		int lump = -1;
		const auto &all = Lumps().lumps;
		for (int i = 0; i < int(all.size()); i++)
		{
			if (all[i].container == container && stricmp(all[i].name.c_str(), root.c_str()) == 0) lump = i;
		}
		return lump;
	}

	int CompileRoots(int container, const std::vector<std::string> &roots)
	{
		int errors = 0;
		for (const auto &root : roots)
		{
			const int lump = RootLump(container, root);
			if (lump < 0) return errors + 1;
			errors += zs::CompileScriptLump(lump);
			if (errors > 0)
			{
				zs::DiscardScriptFunctions();
				return errors;
			}
		}
		return zs::BuildScriptFunctions();
	}
}

zs_harness::Files zs_harness::ReadDirectory(const std::string &dir)
{
	Files files;
	for (const auto &entry : std::filesystem::recursive_directory_iterator(dir))
	{
		if (!entry.is_regular_file()) continue;
		std::ifstream in(entry.path(), std::ios::binary);
		std::stringstream text;
		text << in.rdbuf();
		std::string name = std::filesystem::relative(entry.path(), dir).generic_string();
		files.push_back({ name, text.str() });
	}
	std::sort(files.begin(), files.end());
	return files;
}

void zs_harness::RegisterClasses()
{
	static bool registered = false;
	if (!registered) PClass::StaticInit();
	registered = true;
}

// [rc4l] Frees the last load as a restart does, before the process's statics go, so a leak check at exit sees only what a load loses.
static void FreeAtExit()
{
	GC::FullGC();
	zs::UnloadScripts();
	PClass::ClearRuntimeData();
}

bool zs_harness::Start()
{
	static int started = -1;
	if (started >= 0) return started == 0;
	atexit(FreeAtExit);

	RegisterClasses();
	zs::SetLumpSource(&Lumps());
	zs::ActorCodegenHooks.LenientLibraryClasses = true;

	Files library;
	for (const auto &f : ReadDirectory(ZS_LIBRARY_DIR))
	{
		if (f.first == "zscript.txt" || f.first.rfind("zscript/", 0) == 0) library.push_back(f);
	}
	Lumps().Add("fua_core", library);
	started = zs::LoadScripts() ? 0 : 1;
	return started == 0;
}

bool zs_harness::Reload(const std::vector<std::pair<std::string, Files>> &mods, bool build)
{
	if (!Start()) return false;
	Lumps().loading.clear();
	for (const auto &mod : mods) Lumps().loading.push_back(Lumps().Add(mod.first, mod.second));
	GC::FullGC();
	zs::UnloadScripts();
	PClass::ClearRuntimeData();
	return zs::LoadScripts(build);
}

int zs_harness::Compile(const Files &files, const std::vector<std::string> &roots)
{
	const int container = Lumps().Add("test" + std::to_string(Lumps().containers.size()), files);
	return CompileRoots(container, roots);
}

int zs_harness::CompileInLibrary(const Files &files, const std::vector<std::string> &roots)
{
	return CompileRoots(Lumps().AddTo(0, files), roots);
}

bool zs_harness::Parse(const std::string &text)
{
	zs::EvalLumpSource lumps;
	lumps.base = &Lumps();
	lumps.name = "fuzz.zs";
	lumps.text = text;
	zs::SetLumpSource(&lumps);
	bool parsed = true;
	zs::FScriptPosition::ResetErrorCounter();
	try
	{
		zs::ZCCParseState state;
		zs::ParseOneScript(zs::EvalLump, state);
	}
	catch (CDoomError &)
	{
		parsed = false;
	}
	zs::SetLumpSource(&Lumps());
	return parsed;
}

bool zs_harness::DumpSymbols(const Files &files, const std::string &root, std::string &dump)
{
	const int lump = RootLump(Lumps().Add("symbols" + std::to_string(Lumps().containers.size()), files), root);
	if (lump < 0) return false;
	zs::FScriptPosition::ResetErrorCounter();
	try
	{
		zs::ZCCParseState state;
		zs::ParseOneScript(lump, state);
		dump = zs_symbols::Dump(state.TopNode);
	}
	catch (CDoomError &err)
	{
		Printf("%s\n", err.GetMessage());
		return false;
	}
	return true;
}

bool zs_harness::CallStatic(const char *cls, const char *func)
{
	zs::VMFunction *fn = PClass::FindFunction(FName(cls), FName(func));
	if (fn == nullptr) return false;
	try
	{
		zs::VMCall(fn, nullptr, 0, nullptr, 0);
	}
	catch (zs::CVMAbortException &err)
	{
		err.MaybePrintMessage();
		Printf("%s", err.stacktrace.GetChars());
		return false;
	}
	return true;
}
