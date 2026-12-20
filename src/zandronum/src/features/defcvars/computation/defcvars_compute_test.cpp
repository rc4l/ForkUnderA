// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/defcvars/computation/defcvars_compute.h"

#include <gtest/gtest.h>

#include <string>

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

TEST(Defcvars, VerdictRefusesBlockedAndProtectedThenNeedsArchive)
{
	EXPECT_EQ(ComputeDefcvarsVerdict(true, true, false, true), Verdict::Blocked);
	EXPECT_EQ(ComputeDefcvarsVerdict(true, false, false, false), Verdict::Blocked);
	EXPECT_EQ(ComputeDefcvarsVerdict(false, true, true, true), Verdict::Blocked);
	EXPECT_EQ(ComputeDefcvarsVerdict(false, false, true, false), Verdict::Unknown);
	EXPECT_EQ(ComputeDefcvarsVerdict(false, true, false, false), Verdict::NotArchived);
	EXPECT_EQ(ComputeDefcvarsVerdict(false, true, false, true), Verdict::Set);
}
