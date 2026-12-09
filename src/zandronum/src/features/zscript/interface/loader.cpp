// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The order follows uzdoom@da81b347eaa009b5a88a1aaf1d4b9406ffacc05f: PType::StaticInit after the classes, InitImports before the first lump, FunctionBuildList.Build after the last.

#include "features/zscript/interface/loader.h"
#include "features/zscript/compat/engine.h"
#include "features/zscript/compat/filesystem.h"
#include "features/zscript/core/types.h"
#include "features/zscript/frontend/zcc_parser.h"
#include "features/zscript/frontend/zcc_compile.h"
#include "features/zscript/backend/vmbuilder.h"

namespace zs {

void InitImports();

void InitScriptSystem()
{
	Namespaces.GlobalNamespace = Namespaces.NewNamespace(0);
	PType::StaticInit();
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
	ZCCCompiler cc(state, nullptr, symtable, newns, lump, state.ParseVersion);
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

int BuildScriptFunctions()
{
	FScriptPosition::ResetErrorCounter();
	FunctionBuildList.Build();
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

} // namespace zs
