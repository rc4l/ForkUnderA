// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Tests for the config resets keyed by Version-fua.

#include "features/config-migrate/computation/configmigrate_compute.h"

#include <gtest/gtest.h>

#include <cstring>

using namespace zx::configmigrate;

namespace
{
	const ConfigReset kTable[] =
	{
		{ 1, "a" },
		{ 3, "b" },
		{ 2, "c" },
		{ 3, "a" },
	};
	const size_t kCount = sizeof(kTable) / sizeof(kTable[0]);
}

TEST(ConfigMigrate, VersionIsTheTablesHighest)
{
	EXPECT_EQ(3, ComputeConfigVersion(kTable, kCount));
	EXPECT_EQ(0, ComputeConfigVersion(kTable, 0));
}

TEST(ConfigMigrate, LastVersionReadsOnlyAPlainNumber)
{
	EXPECT_EQ(0, ComputeConfigLastVersion(NULL));
	EXPECT_EQ(0, ComputeConfigLastVersion(""));
	EXPECT_EQ(0, ComputeConfigLastVersion("abc"));
	EXPECT_EQ(0, ComputeConfigLastVersion("2x"));
	EXPECT_EQ(0, ComputeConfigLastVersion("-4"));
	EXPECT_EQ(0, ComputeConfigLastVersion("99999999999"));
	EXPECT_EQ(0, ComputeConfigLastVersion("0"));
	EXPECT_EQ(7, ComputeConfigLastVersion("7"));
}

TEST(ConfigMigrate, ResetsAreTheRowsNewerThanTheConfigEachOnce)
{
	const std::vector<const char *> all = ComputeConfigResets(kTable, kCount, 0);
	ASSERT_EQ(3u, all.size());
	EXPECT_STREQ("a", all[0]);
	EXPECT_STREQ("b", all[1]);
	EXPECT_STREQ("c", all[2]);

	const std::vector<const char *> fromTwo = ComputeConfigResets(kTable, kCount, 2);
	ASSERT_EQ(2u, fromTwo.size());
	EXPECT_STREQ("b", fromTwo[0]);
	EXPECT_STREQ("a", fromTwo[1]);

	EXPECT_TRUE(ComputeConfigResets(kTable, kCount, 3).empty());
}

TEST(ConfigMigrate, ReplayGoesBackOffForConfigsSavedBeforeItsDefaultChanged)
{
	const int version = ComputeConfigVersion();
	EXPECT_GE(version, 1);

	const std::vector<const char *> old = ComputeConfigResets(0);
	bool replay = false;
	for (const char *name : old) replay = replay || strcmp(name, "cl_fua_replay") == 0;
	EXPECT_TRUE(replay);

	EXPECT_TRUE(ComputeConfigResets(version).empty());
}

TEST(ConfigMigrate, PacketCompressionGoesToItsCheapLevelForConfigsSavedBeforeVersionTwo)
{
	bool fromOne = false, fromTwo = false;
	for (const char *name : ComputeConfigResets(1)) fromOne = fromOne || strcmp(name, "net_zstd_level") == 0;
	for (const char *name : ComputeConfigResets(2)) fromTwo = fromTwo || strcmp(name, "net_zstd_level") == 0;
	EXPECT_TRUE(fromOne);
	EXPECT_FALSE(fromTwo);
}

TEST(ConfigMigrate, RenamesAreTheRowsNewerThanTheConfigAndCountTowardTheVersion)
{
	const ConfigRename table[] =
	{
		{ 2, "x", "y" },
		{ 5, "p", "q" },
	};
	EXPECT_EQ(5, ComputeConfigVersion(table, 2));
	EXPECT_EQ(0, ComputeConfigVersion(table, 0));

	const std::vector<ConfigRename> all = ComputeConfigRenames(table, 2, 0);
	ASSERT_EQ(2u, all.size());
	EXPECT_STREQ("x", all[0].from);
	EXPECT_STREQ("q", all[1].to);

	const std::vector<ConfigRename> fromTwo = ComputeConfigRenames(table, 2, 2);
	ASSERT_EQ(1u, fromTwo.size());
	EXPECT_STREQ("p", fromTwo[0].from);

	EXPECT_TRUE(ComputeConfigRenames(table, 2, 5).empty());
}

TEST(ConfigMigrate, DoomAutoloadSectionsMoveUnderDoomIdForConfigsSavedBeforeVersionThree)
{
	bool fromTwo = false;
	for (const ConfigRename &row : ComputeConfigRenames(2))
	{
		fromTwo = fromTwo || (strcmp(row.from, "doom.doom2.commercial.Autoload") == 0 && strcmp(row.to, "doom.id.doom2.commercial.Autoload") == 0);
	}
	EXPECT_TRUE(fromTwo);
	EXPECT_TRUE(ComputeConfigRenames(3).empty());
	EXPECT_GE(ComputeConfigVersion(), 3);
}

TEST(ConfigMigrate, MusicGoesToFluidSynthAndNukedOplForConfigsSavedBeforeVersionFour)
{
	bool core = false, device = false, coreAtFour = false;
	for (const char *name : ComputeConfigResets(3))
	{
		core = core || strcmp(name, "opl_core") == 0;
		device = device || strcmp(name, "snd_mididevice") == 0;
	}
	for (const char *name : ComputeConfigResets(4)) coreAtFour = coreAtFour || strcmp(name, "opl_core") == 0;
	EXPECT_TRUE(core);
	EXPECT_TRUE(device);
	EXPECT_FALSE(coreAtFour);
	EXPECT_GE(ComputeConfigVersion(), 4);
}

TEST(ConfigMigrate, FluidSynthEffectsGoOffForConfigsSavedBeforeVersionFive)
{
	bool reverb = false, chorus = false, reverbAtFive = false;
	for (const char *name : ComputeConfigResets(4))
	{
		reverb = reverb || strcmp(name, "fluid_reverb") == 0;
		chorus = chorus || strcmp(name, "fluid_chorus") == 0;
	}
	for (const char *name : ComputeConfigResets(5)) reverbAtFive = reverbAtFive || strcmp(name, "fluid_reverb") == 0;
	EXPECT_TRUE(reverb);
	EXPECT_TRUE(chorus);
	EXPECT_FALSE(reverbAtFive);
	EXPECT_GE(ComputeConfigVersion(), 5);
}

TEST(ConfigMigrate, SeamlessWallsTurnOnForConfigsSavedBeforeVersionSix)
{
	bool fromFive = false, fromSix = false;
	for (const char *name : ComputeConfigResets(5)) fromFive = fromFive || strcmp(name, "r_seamless") == 0;
	for (const char *name : ComputeConfigResets(6)) fromSix = fromSix || strcmp(name, "r_seamless") == 0;
	EXPECT_TRUE(fromFive);
	EXPECT_FALSE(fromSix);
	EXPECT_GE(ComputeConfigVersion(), 6);
}

TEST(ConfigMigrate, AutocompatTurnsOnForConfigsSavedBeforeVersionSeven)
{
	bool fromSix = false, fromSeven = false;
	for (const char *name : ComputeConfigResets(6)) fromSix = fromSix || strcmp(name, "sv_autocompat") == 0;
	for (const char *name : ComputeConfigResets(7)) fromSeven = fromSeven || strcmp(name, "sv_autocompat") == 0;
	EXPECT_TRUE(fromSix);
	EXPECT_FALSE(fromSeven);
	EXPECT_GE(ComputeConfigVersion(), 7);
}

TEST(ConfigMigrate, UZDoomsLightFogAndTextScaleDefaultsReachConfigsSavedBeforeVersionEight)
{
	const auto resets = [](int version, const char *cvar)
	{
		for (const char *name : ComputeConfigResets(version)) if (strcmp(name, cvar) == 0) return true;
		return false;
	};
	for (const char *cvar : { "r_lightmode", "r_fogmode", "con_scaletext", "con_virtualwidth", "con_virtualheight" })
	{
		EXPECT_TRUE(resets(7, cvar)) << cvar;
		EXPECT_FALSE(resets(8, cvar)) << cvar;
	}
	EXPECT_GE(ComputeConfigVersion(), 8);
}
