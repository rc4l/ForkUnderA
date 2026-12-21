// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/defcvars/computation/defcvars_compute.h"

#include <gtest/gtest.h>

#include <string>

#ifdef ZX_ENGINE_SRC
#include <filesystem>
#include <fstream>
#include <regex>
#endif

using namespace zx::defcvars;

TEST(Defcvars, VersionsFrom219ToUzdoomsLastRunLoad)
{
	EXPECT_EQ(ComputeDefcvarsVersion(218), VersionCheck::TooOld);
	EXPECT_EQ(ComputeDefcvarsVersion(219), VersionCheck::Ok);
	EXPECT_EQ(ComputeDefcvarsVersion(234), VersionCheck::Ok);
	EXPECT_EQ(ComputeDefcvarsVersion(235), VersionCheck::TooNew);
}

TEST(Defcvars, OnlyEngineAndIwadFilesLoad)
{
	EXPECT_TRUE(ComputeDefcvarsFileAllowed(0, 1));
	EXPECT_TRUE(ComputeDefcvarsFileAllowed(1, 1));
	EXPECT_FALSE(ComputeDefcvarsFileAllowed(2, 1));
}

TEST(Defcvars, OldLumpsAreLowerCased)
{
	EXPECT_EQ(ComputeDefcvarsName("Gamma", 219), "gamma");
	EXPECT_EQ(ComputeDefcvarsName("FULLSCREEN", 219), "fullscreen");
	EXPECT_EQ(ComputeDefcvarsName("Snd_MusicVolume", 219), "snd_musicvolume");
	EXPECT_EQ(ComputeDefcvarsName("Gamma", 220), "Gamma");
}

TEST(Defcvars, UzdoomsNewNamesMapToFuasOld)
{
	EXPECT_EQ(ComputeDefcvarsName("vid_gamma", 234), "gamma");
	EXPECT_EQ(ComputeDefcvarsName("Vid_Fullscreen", 220), "fullscreen");
	EXPECT_EQ(ComputeDefcvarsName("VID_GAMMA", 219), "gamma");
	EXPECT_EQ(ComputeDefcvarsName("vid_gammax", 234), "vid_gammax");
}

TEST(Defcvars, RemovedCvarsAreDropped)
{
	EXPECT_EQ(ComputeDefcvarsName("CD_Drive", 219), "");
	EXPECT_EQ(ComputeDefcvarsName("cd_drive", 220), "cd_drive");
	EXPECT_EQ(ComputeDefcvarsName("Mouse_Sensitivity", 219), "");
	EXPECT_EQ(ComputeDefcvarsName("m_noprescale", 220), "");
	EXPECT_EQ(ComputeDefcvarsName("m_noprescale", 221), "m_noprescale");
}

TEST(Defcvars, BlocklistIgnoresCase)
{
	EXPECT_TRUE(ComputeDefcvarsBlocklisted("in_mouse"));
	EXPECT_TRUE(ComputeDefcvarsBlocklisted("Vid_Adapter"));
	EXPECT_TRUE(ComputeDefcvarsBlocklisted("sentstats_hwr_done"));
	EXPECT_FALSE(ComputeDefcvarsBlocklisted("vid_gamma"));
	EXPECT_FALSE(ComputeDefcvarsBlocklisted("in_mous"));
}

TEST(Defcvars, VerdictRefusesBlockedAndProtectedThenNetcodeThenNeedsArchive)
{
	EXPECT_EQ(ComputeDefcvarsVerdict(true, false, true, false, true), Verdict::Blocked);
	EXPECT_EQ(ComputeDefcvarsVerdict(true, false, false, false, false), Verdict::Blocked);
	EXPECT_EQ(ComputeDefcvarsVerdict(false, true, true, true, true), Verdict::Blocked);
	EXPECT_EQ(ComputeDefcvarsVerdict(false, false, false, true, false), Verdict::Unknown);
	EXPECT_EQ(ComputeDefcvarsVerdict(false, true, false, false, true), Verdict::Unknown);
	EXPECT_EQ(ComputeDefcvarsVerdict(false, true, true, false, true), Verdict::Netcode);
	EXPECT_EQ(ComputeDefcvarsVerdict(false, true, true, false, false), Verdict::Netcode);
	EXPECT_EQ(ComputeDefcvarsVerdict(false, false, true, false, false), Verdict::NotArchived);
	EXPECT_EQ(ComputeDefcvarsVerdict(false, false, true, false, true), Verdict::Set);
}

TEST(Defcvars, NetcodeCvarsAreRefusedByFlagPrefixOrName)
{
	EXPECT_TRUE(ComputeDefcvarsNetcode("anything", true, false, false));
	EXPECT_TRUE(ComputeDefcvarsNetcode("name", false, true, false));
	EXPECT_TRUE(ComputeDefcvarsNetcode("dmflags", false, false, true));
	EXPECT_TRUE(ComputeDefcvarsNetcode("FUA_SNAP_CULL_DIST", false, false, false));
	EXPECT_TRUE(ComputeDefcvarsNetcode("fua_csnap_cull_far", false, false, false));
	EXPECT_TRUE(ComputeDefcvarsNetcode("fua_net_anything", false, false, false));
	EXPECT_TRUE(ComputeDefcvarsNetcode("net_zstd_level", false, false, false));
	EXPECT_TRUE(ComputeDefcvarsNetcode("sv_maxpacketsize", false, false, false));
	EXPECT_TRUE(ComputeDefcvarsNetcode("Cl_Predict_Players", false, false, false));
	EXPECT_TRUE(ComputeDefcvarsNetcode("demo_pure", false, false, false));
	EXPECT_FALSE(ComputeDefcvarsNetcode("r_spriteadjust", false, false, false));
	EXPECT_FALSE(ComputeDefcvarsNetcode("cl_bloodtype", false, false, false));
	EXPECT_FALSE(ComputeDefcvarsNetcode("fua_sna", false, false, false));
	EXPECT_FALSE(ComputeDefcvarsNetcode("", false, false, false));
}

#ifdef ZX_ENGINE_SRC
namespace {

// [Doruk-Aksoy] The engine's netcode sources: network/, the client's and server's cl_ and sv_ files, unlagged, player info and every features/net-* folder.
bool IsNetcodeSource(const std::string &rel)
{
	if (rel.size() < 4 || rel.compare(rel.size() - 4, 4, ".cpp") != 0) return false;
	if (rel.find("_test.cpp") != std::string::npos || rel.find("_compute.cpp") != std::string::npos) return false;
	if (rel.compare(0, 8, "network/") == 0 || rel.compare(0, 13, "features/net-") == 0) return true;
	if (rel == "network.cpp" || rel == "unlagged.cpp" || rel == "d_netinfo.cpp") return true;
	return rel.find('/') == std::string::npos && (rel.compare(0, 3, "sv_") == 0 || rel.compare(0, 3, "cl_") == 0);
}

bool HasFlag(const std::string &flags, const char *flag)
{
	return std::regex_search(flags, std::regex(std::string("\\b") + flag + "\\b"));
}

} // namespace

// [Doruk-Aksoy] Every cvar the netcode sources define is refused, so a new one ComputeDefcvarsNetcode misses fails here; Flag and Mask cvars are views on cl_clientflags, never archived.
TEST(Defcvars, NetcodeSourcesAreAllRefused)
{
	const std::filesystem::path root(ZX_ENGINE_SRC);
	const std::regex cvar(R"(^\s*(?:CUSTOM_)?CVAR\s*\(\s*(\w+)\s*,\s*(\w+)\s*,[^,]+,\s*([^)]*)\))");
	int seen = 0;
	std::string missed;
	for (const auto &entry : std::filesystem::recursive_directory_iterator(root))
	{
		if (!entry.is_regular_file()) continue;
		const std::string rel = std::filesystem::relative(entry.path(), root).generic_string();
		if (!IsNetcodeSource(rel)) continue;
		std::ifstream in(entry.path());
		std::string line;
		std::smatch m;
		while (std::getline(in, line))
		{
			if (!std::regex_search(line, m, cvar)) continue;
			seen++;
			const std::string type = m[1], name = m[2], flags = m[3];
			if (type == "Flag" || type == "Mask") continue;
			const bool isProtected = HasFlag(flags, "CVAR_NOSET") || HasFlag(flags, "CVAR_PASSWORD") || HasFlag(flags, "CVAR_DEBUGONLY")
				|| HasFlag(flags, "CVAR_FUA_DEV_MODE") || HasFlag(flags, "CVAR_FUA_DIAG_ONLY");
			const bool netcode = ComputeDefcvarsNetcode(name, HasFlag(flags, "CVAR_NOSETBYACS"), HasFlag(flags, "CVAR_USERINFO"), HasFlag(flags, "CVAR_SERVERINFO"));
			if (!isProtected && !netcode) missed += " " + rel + ":" + name;
		}
	}
	EXPECT_GT(seen, 100);
	EXPECT_TRUE(missed.empty()) << "netcode cvars DEFCVARS could set:" << missed;
}
#endif
