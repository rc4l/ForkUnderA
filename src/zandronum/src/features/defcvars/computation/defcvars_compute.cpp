// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/defcvars/computation/defcvars_compute.h"

#include <cctype>
#include <cstring>
#include <string>

namespace zx { namespace defcvars {

namespace {

std::string Lower(const std::string &s)
{
	std::string out = s;
	for (char &c : out) c = (char)std::tolower((unsigned char)c);
	return out;
}

const char *const kBlocklist[] = {
	"disablecrashlog", "gl_control_tear", "in_mouse", "joy_dinput", "joy_ps2raw", "joy_xinput",
	"k_allowfullscreentoggle", "k_mergekeys", "m_swapbuttons", "queryiwad_key", "vid_gpuswitch",
	"vr_enable_quadbuffered", "m_filter", "gl_debug", "vid_adapter", "sys_statsenabled47",
	"sys_statsenabled49", "anonstats_statsenabled411", "save_dir", "sys_statsport", "sys_statshost",
	"anonstats_port", "anonstats_host", "sentstats_hwr_done",
};

// [Doruk-Aksoy] Snapshot, transport and server settings, by the start of their names.
const char *const kNetcodePrefixes[] = { "fua_snap", "fua_csnap", "fua_net", "net_", "sv_" };

// [Doruk-Aksoy] The client's network settings that neither a flag nor a prefix marks (cl_main.cpp, cl_pred.cpp, cl_demo.cpp, d_netinfo.cpp); the NetcodeSourcesAreAllRefused test fails when one is missing.
const char *const kNetcodeNames[] = {
	"cl_allycolor", "cl_autoready", "cl_backupcommands", "cl_connect_flags", "cl_connectsound", "cl_emulatepacketloss",
	"cl_enemycolor", "cl_hitscandecalhack", "cl_joinpassword", "cl_keepserversettings", "cl_motdtime", "cl_overrideplayercolors",
	"cl_password", "cl_predict_players", "cl_showcommands", "cl_showonetickpredictionerrors", "cl_showpacketloss",
	"cl_showpredictionsuccess", "cl_showspawnnames", "cl_showwarnings", "cl_taunts", "cl_useskulltagmouse", "demo_pure",
};

} // namespace

VersionCheck ComputeDefcvarsVersion(int version)
{
	if (version > kMaxVersion) return VersionCheck::TooNew;
	if (version < kMinVersion) return VersionCheck::TooOld;
	return VersionCheck::Ok;
}

bool ComputeDefcvarsFileAllowed(int file, int lastEngineFile)
{
	return file <= lastEngineFile;
}

std::string ComputeDefcvarsName(const std::string &name, int version)
{
	std::string out = name;
	if (version < 220)
	{
		out = Lower(out);
		// [Doruk-Aksoy] UZDoom stops the whole lump at a removed cvar; only its own entry is dropped here.
		if (out == "cd_drive") return std::string();
	}
	if (version < 221 && (out == "mouse_sensitivity" || out == "m_noprescale")) return std::string();
	// [Doruk-Aksoy] UZDoom renamed these at 220; FUA kept the old names, so the new ones map back.
	const std::string lower = Lower(out);
	if (lower == "vid_gamma") return "gamma";
	if (lower == "vid_fullscreen") return "fullscreen";
	return out;
}

bool ComputeDefcvarsBlocklisted(const std::string &name)
{
	const std::string lower = Lower(name);
	for (const char *blocked : kBlocklist)
	{
		if (lower == blocked) return true;
	}
	return false;
}

bool ComputeDefcvarsNetcode(const std::string &name, bool noSetByAcs, bool userInfo, bool serverInfo)
{
	if (noSetByAcs || userInfo || serverInfo) return true;
	const std::string lower = Lower(name);
	for (const char *prefix : kNetcodePrefixes)
	{
		if (lower.compare(0, std::strlen(prefix), prefix) == 0) return true;
	}
	for (const char *netcode : kNetcodeNames)
	{
		if (lower == netcode) return true;
	}
	return false;
}

Verdict ComputeDefcvarsVerdict(bool blocklisted, bool netcode, bool exists, bool isProtected, bool archived)
{
	if (blocklisted || (exists && isProtected)) return Verdict::Blocked;
	if (!exists) return Verdict::Unknown;
	if (netcode) return Verdict::Netcode;
	return archived ? Verdict::Set : Verdict::NotArchived;
}

}} // namespace zx::defcvars
