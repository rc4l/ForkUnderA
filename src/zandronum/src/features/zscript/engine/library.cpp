// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The engine's lumps as the compiler's source, the loads from LoadActors and on first use, fua_zs_eval and fua_zs_warnings.

#include "c_dispatch.h"
#include "v_text.h"
#include "w_wad.h"
#include "network.h"
#include "sv_main.h"
#include <set>
#include "features/net-replication/heldstate.h"
#include "p_pspr.h"
#include "features/zscript/engine/library.h"
#include "features/zscript/engine/actors.h"
#include "features/zscript/engine/events.h"
#include "features/zscript/engine/netwire.h"
#include "features/zscript/compat/filesystem.h"
#include "features/zscript/computation/evalsource_compute.h"
#include "features/zscript/interface/eval.h"
#include "features/zscript/interface/loader.h"
#include "features/zscript/interface/loadreport.h"
#include "features/zscript/computation/oppairs_compute.h"
#include "features/zscript/vm/vmpairs.h"
#include "features/zscript/zscript.h"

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
	std::vector<int> LumpsNamed(const char *name) const override
	{
		std::vector<int> found;
		int lastlump = 0, lump;
		while ((lump = Wads.FindLump(name, &lastlump)) != -1) found.push_back(lump);
		return found;
	}
	// [rc4l] Found as UZDoom's ParseScripts finds them, by the lump name ZSCRIPT.
	std::vector<int> ScriptRoots() const override
	{
		std::vector<int> roots;
		int lastlump = 0, lump;
		while ((lump = Wads.FindLump("ZSCRIPT", &lastlump)) != -1) roots.push_back(lump);
		return roots;
	}
	// [rc4l] Each mod lump a script includes is authenticated once, however often a load that skips a mod parses it again.
	mutable std::set<int> Authenticated;
	void Included(int lump) const override
	{
		if (Wads.GetLumpFile(lump) > 0 && Authenticated.insert(lump).second) NETWORK_AddLumpForAuthentication(lump);
	}
};

WadLumps EngineLumps;

// [rc4l] Ends the handlers and closes the script menus while their classes still stand.
void BeforeScriptsUnload()
{
	ShutdownEventHandlers();
	ForgetScriptMenus();
	ForgetDecorateCalls();
	zx::netreplication::TrackHeldAmounts(false);
	FPSpriteLayers::ObjectsWanted = false;
}

// [rc4l] Reads from the engine's lumps, with the actor hooks in place and nothing kept of an earlier load's classes.
void PrepareLoad()
{
	SetLumpSource(&EngineLumps);
	BeforeUnload = BeforeScriptsUnload;
	InstallActorHooks();
	InstallDecorateCalls();
	InstallNetWireHooks();
	ForgetActorClasses();
}

} // namespace

bool HasModScripts()
{
	for (int lump : EngineLumps.ScriptRoots())
	{
		if (Wads.GetLumpFile(lump) > 0) return true;
	}
	return false;
}

void LoadModScripts()
{
	if (!HasModScripts()) return;
	PrepareLoad();
	EngineLumps.Authenticated.clear();
	LoadScripts(false);
}

void BuildModScripts()
{
	BuildLoadedScripts();
	StartStaticHandlers();
	// [rc4l] A server sends the held amounts script changes, which no command of FUA's C++ sends.
	zx::netreplication::TrackHeldAmounts(ScriptsLoaded());
	FPSpriteLayers::ObjectsWanted = ScriptsLoaded();
}

bool EnsureScriptLibrary()
{
	if (ScriptsLoaded()) return true;
	PrepareLoad();
	return LoadScripts();
}

} // namespace zs

// [rc4l] A server's launcher replies carry each mod's warning counts from here, since the registry cannot include features/zscript.
static const bool ScriptWarningSourceInstalled = ( SERVER_SERVERREGISTRY_SetScriptWarningSource( zs::ModWarningLines ), true );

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

#ifdef FUA_DIAGNOSTICS
// [rc4l] Whether the interpreter counts the instruction pairs it runs back to back, for fua_zs_pairs.
CUSTOM_CVAR (Bool, fua_zs_countpairs, false, CVAR_FUA_DEV_MODE)
{
	zs::PairCounting = self;
}

// [rc4l] Prints the n instruction pairs run most since the counts were cleared, every one with 0, or clears them with clear.
DEV_MODE_CCMD (fua_zs_pairs)
{
	if (argv.argc() > 1 && !stricmp(argv[1], "clear"))
	{
		zs::ClearPairs();
		return;
	}
	const size_t n = argv.argc() > 1 ? size_t(atoi(argv[1])) : 20;
	uint64_t total = 0;
	for (const zs::OpPairCount &p : zs::ComputeTopPairs(zs::PairCounts(), 0)) total += p.Count;
	Printf("zspairs total %llu\n", (unsigned long long)total);
	for (const zs::OpPairCount &p : zs::ComputeTopPairs(zs::PairCounts(), n))
		Printf("zspair %s %s %llu\n", zs::OpcodeName(p.First), zs::OpcodeName(p.Second), (unsigned long long)p.Count);
}
#endif

// [rc4l] Lists what each mod's ZScript met that FUA stubs, refuses or left out; the load's summary asks players to run it, so it is no dev-mode tool.
CCMD (fua_zs_warnings)
{
	zs::PrintLoadWarnings();
}
