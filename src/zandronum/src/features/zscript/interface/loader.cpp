// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The order follows uzdoom@da81b347eaa009b5a88a1aaf1d4b9406ffacc05f: PType::StaticInit after the classes, InitImports before the first lump, FunctionBuildList.Build after the last; the teardown follows its PClass::StaticShutdown.

#include <algorithm>

#include "features/zscript/interface/loader.h"
#include "features/zscript/compat/engine.h"
#include "features/zscript/compat/filesystem.h"
#include "features/zscript/core/types.h"
#include "features/zscript/frontend/zcc_parser.h"
#include "features/zscript/frontend/zcc_compile_doom.h"
#include "features/zscript/backend/codegen_doom.h"
#include "features/zscript/backend/vmbuilder.h"
#include "features/zscript/interface/loadreport.h"
#include "features/zscript/interface/eventslots.h"
#include "features/zscript/interface/netfields.h"
#include "features/zscript/interface/overrides.h"
#include "features/zscript/interface/standins.h"

namespace zs {

void InitImports();
void ClearImports();

namespace {

bool Loaded = false;
// [rc4l] False between a load that leaves its functions for later and BuildLoadedScripts.
bool Built = true;

// [rc4l] Compiles one root, a parse that throws counting as one error at least.
int CompileRoot(int lump)
{
	try
	{
		return CompileScriptLump(lump);
	}
	catch (CRecoverableError &err)
	{
		Printf(TEXTCOLOR_RED "%s\n", err.GetMessage());
		return std::max(FScriptPosition::ErrorCounter, 1);
	}
}

// [rc4l] Frees what a load made but its classes: the values in their defaults while the types still exist, then the functions, types and symbols.
void FreeScriptData()
{
	FunctionBuildList.Discard();
	for (auto p : PClass::FunctionPtrList) *p = nullptr;
	PClass::FunctionPtrList.Clear();
	PClass::bVMOperational = false;
	for (auto cls : PClass::m_Types) cls->DestroyScriptValues();
	ClearStandIns();
	ClearScriptOverrides();
	ClearEventSlots();
	ClearNetFields();
	for (auto cls : PClass::m_Types) cls->ForgetScriptData();
	VMFunction::DeleteAll();
	ClearImports();
	ClearTypes();
	Namespaces.ReleaseSymbols();
	ClassDataAllocator.FreeAllBlocks();
}

} // namespace

void InitScriptSystem()
{
	Namespaces.GlobalNamespace = Namespaces.NewNamespace(0);
	PType::StaticInit();
	SetDoomCompileEnvironment();
	StateLabels.Clear();
	InitImports();
	FScriptPosition::ResetErrorCounter();
}

int CompileScriptLump(int lump)
{
	FScriptPosition::ResetErrorCounter();
	FScriptPosition::StrictErrors = true;

	ZCCParseState state;
	auto newns = ParseOneScript(lump, state);
	PSymbolTable symtable;
	ZCCDoomCompiler cc(state, nullptr, symtable, newns, lump, state.ParseVersion);
	cc.Compile();

	if (FScriptPosition::ErrorCounter > 0)
	{
		Printf(TEXTCOLOR_RED "%d errors, %d warnings while compiling %s\n", FScriptPosition::ErrorCounter, FScriptPosition::WarnCounter, fileSystem.GetFileFullPath(lump).c_str());
	}
	else if (FScriptPosition::WarnCounter > 0)
	{
		Printf(TEXTCOLOR_ORANGE "%d warnings while compiling %s\n", FScriptPosition::WarnCounter, fileSystem.GetFileFullPath(lump).c_str());
	}
	return FScriptPosition::ErrorCounter;
}

int BuildScriptFunctions(bool stubModBodies)
{
	FScriptPosition::ResetErrorCounter();
	FunctionBuildList.Build(stubModBodies);
	if (FScriptPosition::ErrorCounter > 0)
	{
		Printf(TEXTCOLOR_RED "%d errors while building script functions\n", FScriptPosition::ErrorCounter);
	}
	if (FScriptPosition::ErrorCounter == 0) PClass::bVMOperational = true;
	return FScriptPosition::ErrorCounter;
}

void DiscardScriptFunctions()
{
	FunctionBuildList.Discard();
}

// [rc4l] What a load does once its functions are built.
static void FinishLoad()
{
	Loaded = true;
	FindScriptOverrides();
	FindEventSlots();
	BuildNetSchemas();
	PrintLoadSummaries();
}

bool LoadScripts(bool build)
{
	const LumpSource *source = GetLumpSource();
	const std::vector<int> roots = source != nullptr ? source->ScriptRoots() : std::vector<int>();
	const unsigned int mark = PClass::m_Types.Size();
	std::vector<int> skipped;
	for (;;)
	{
		ClearLoadWarnings();
		for (int lump : skipped) AddLoadWarning(fileSystem.GetFileContainer(lump), WarnKind::Skipped, fileSystem.GetFileFullName(lump, false), "");
		InitScriptSystem();
		int libraryErrors = 0;
		bool haveLibrary = false;
		int failed = -1;
		for (int lump : roots)
		{
			if (std::find(skipped.begin(), skipped.end(), lump) != skipped.end()) continue;
			const int errors = CompileRoot(lump);
			if (fileSystem.GetFileContainer(lump) == 0)
			{
				haveLibrary = true;
				libraryErrors += errors;
			}
			else if (errors > 0) failed = lump;
			if (errors > 0) break;
		}
		if (!haveLibrary) libraryErrors++;
		if (libraryErrors == 0 && failed < 0 && build) libraryErrors = BuildScriptFunctions(true);
		if (libraryErrors == 0 && failed < 0) break;

		FreeScriptData();
		PClass::StaticRemoveSince(mark);
		if (failed < 0)
		{
			Printf(TEXTCOLOR_RED "FUA's script library did not compile, so no mod's ZScript is loaded.\n");
			return false;
		}
		Printf(TEXTCOLOR_ORANGE "zscript: %s did not compile, so FUA leaves it out.\n", fileSystem.GetFileFullPath(failed).c_str());
		skipped.push_back(failed);
	}
	Built = build;
	if (build) FinishLoad();
	return true;
}

// [rc4l] Bodies that fail become stubs, so building cannot fail the load.
void BuildLoadedScripts()
{
	if (Built) return;
	Built = true;
	BuildScriptFunctions(true);
	FinishLoad();
}

void (*BeforeUnload)() = nullptr;

void UnloadScripts()
{
	if (!Loaded && Built) return;
	if (BeforeUnload != nullptr) BeforeUnload();
	FreeScriptData();
	Loaded = false;
	Built = true;
}

bool ScriptsLoaded()
{
	return Loaded;
}

} // namespace zs
