// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The engine's lumps as the compiler's source, FUA's script library compiled on first use, and fua_zs_eval.

#include "c_dispatch.h"
#include "v_text.h"
#include "w_wad.h"
#include "features/zscript/engine/library.h"
#include "features/zscript/compat/filesystem.h"
#include "features/zscript/computation/evalsource_compute.h"
#include "features/zscript/interface/eval.h"
#include "features/zscript/interface/loader.h"

namespace zs {

namespace {

// [rc4l] FUA's file system as it stands, its first file being the engine's own pk3 as UZDoom's container 0 is.
struct WadLumps : LumpSource
{
	int FindFullName(const char *name) const override { return Wads.CheckNumForFullName(name); }
	int Container(int lump) const override { return Wads.GetLumpFile(lump); }
	int Length(int lump) const override { return Wads.LumpLength(lump); }
	void Read(int lump, void *dest) const override { Wads.ReadLump(lump, dest); }
	FString FullName(int lump) const override { return Wads.GetLumpFullName(lump); }
	FString ContainerName(int container) const override { return Wads.GetWadFullName(container); }
};

WadLumps EngineLumps;

} // namespace

bool EnsureScriptLibrary()
{
	static int errors = -1;
	if (errors >= 0) return errors == 0;
	SetLumpSource(&EngineLumps);
	InitScriptSystem();
	const int root = Wads.CheckNumForFullName("zscript.txt", 0);
	errors = root < 0 ? 1 : CompileScriptLump(root);
	if (errors == 0) errors = BuildScriptFunctions();
	return errors == 0;
}

} // namespace zs

// [rc4l] Runs a line of script statements against FUA's script library, printing what it prints and any error.
DEV_MODE_CCMD (fua_zs_eval)
{
	if (argv.argc() < 2)
	{
		Printf("usage: fua_zs_eval <statements>, such as fua_zs_eval \"Console.Printf(\\\"%%d\\\", 6 * 7)\"\n");
		return;
	}
	if (!zs::EnsureScriptLibrary())
	{
		Printf(TEXTCOLOR_RED "FUA's script library did not compile.\n");
		return;
	}
	zs::EvalLine(zs::ComputeEvalCommandLine(argv.args(), argv.argc(), argv[1]).c_str());
}
