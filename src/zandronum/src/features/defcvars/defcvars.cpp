// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Ported from uzdoom@2b05bfed68 (implement 'defcvars') as UZDoom's d_defcvars.cpp has it now.

#include <string>

#include "doomtype.h"
#include "c_cvars.h"
#include "sc_man.h"
#include "v_text.h"
#include "w_wad.h"
#include "features/defcvars/defcvars.h"
#include "features/defcvars/computation/defcvars_compute.h"

void D_GrabCVarDefaults()
{
	using namespace zx::defcvars;
	// [Doruk-Aksoy] FUA has no CVAR_SYSTEM_ONLY; these flags mark the cvars a lump may not reach.
	const uint32 protectedFlags = CVAR_NOSET | CVAR_PASSWORD | CVAR_DEBUGONLY | CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY;
	int lump, lastlump = 0;
	while ((lump = Wads.FindLump("DEFCVARS", &lastlump)) != -1)
	{
		if (!ComputeDefcvarsFileAllowed(Wads.GetLumpFile(lump), FWadCollection::IWAD_FILENUM))
		{
			Printf(TEXTCOLOR_RED "Cannot load DEFCVARS from a wadfile!\n");
			break;
		}

		FScanner sc(lump);
		sc.MustGetString();
		if (!sc.Compare("version")) sc.ScriptError("Must declare version for defcvars! (currently: %i)", kMaxVersion);
		sc.MustGetNumber();
		const int version = sc.Number;
		const VersionCheck check = ComputeDefcvarsVersion(version);
		if (check == VersionCheck::TooNew) sc.ScriptError("Unsupported version %i (%i supported)", version, kMaxVersion);
		if (check == VersionCheck::TooOld) sc.ScriptError("Version must be at least %i (current version %i)", kMinVersion, kMaxVersion);

		while (sc.GetString())
		{
			if (sc.Compare("set")) sc.MustGetString();
			const std::string name = ComputeDefcvarsName(sc.String, version);
			if (name.empty())
			{
				sc.MustGetString();
				continue;
			}
			FBaseCVar *var = FindCVar(name.c_str(), NULL);
			const uint32 flags = var != NULL ? var->GetFlags() : 0;
			const bool netcode = ComputeDefcvarsNetcode(name, (flags & CVAR_NOSETBYACS) != 0, (flags & CVAR_USERINFO) != 0, (flags & CVAR_SERVERINFO) != 0);
			switch (ComputeDefcvarsVerdict(ComputeDefcvarsBlocklisted(name), netcode, var != NULL, (flags & protectedFlags) != 0, (flags & CVAR_ARCHIVE) != 0))
			{
			case Verdict::Set:
			{
				sc.MustGetString();
				UCVarValue val;
				val.String = sc.String;
				var->SetGenericRepDefault(val, CVAR_String);
				break;
			}
			case Verdict::Blocked:
				sc.ScriptMessage("Cannot set cvar default for blacklisted cvar '%s'", sc.String);
				sc.MustGetString();
				break;
			case Verdict::Netcode:
				// [Doruk-Aksoy] FUA's own refusal: what the netcode reads or sends stays the engine's and the host's.
				sc.ScriptMessage("Cannot set cvar default for netcode cvar '%s'", sc.String);
				sc.MustGetString();
				break;
			case Verdict::NotArchived:
				sc.ScriptMessage("Cannot set cvar default for non-config cvar '%s'", sc.String);
				sc.MustGetString();
				break;
			case Verdict::Unknown:
				sc.ScriptMessage("Unknown cvar '%s' in defcvars", sc.String);
				sc.MustGetString();
				break;
			}
		}
	}
}
