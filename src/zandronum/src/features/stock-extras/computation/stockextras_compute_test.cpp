// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include "features/stock-extras/computation/stockextras_compute.h"

using namespace zx::stockextras;

namespace {
// [Doruk-Aksoy] A full game with the player's autoload on, which loads the extra.
StockExtraIn Loads() { return StockExtraIn{ -1, true, false, false, false, false, false }; }
}

TEST(StockExtras, AClientJoiningAServerLoadsOnlyTheServersFiles)
{
	StockExtraIn s = Loads(); s.gameInfoSays = 1; s.connecting = true;
	EXPECT_FALSE(ComputeLoadStockExtra(s)) << "the server never lists them, so a joining client that adds them fails its lump check";
	s.dedicated = true;
	EXPECT_TRUE(ComputeLoadStockExtra(s)) << "a server still reads them to know the stock checksums";
}

TEST(StockExtras, LoadsByThePlayersSettingUnlessGameInfoSays)
{
	EXPECT_TRUE(ComputeLoadStockExtra(Loads()));
	StockExtraIn off = Loads(); off.autoload = false;
	EXPECT_FALSE(ComputeLoadStockExtra(off));
	off.gameInfoSays = 1;
	EXPECT_TRUE(ComputeLoadStockExtra(off)) << "a mod's GAMEINFO turns it on over the setting";
	StockExtraIn on = Loads(); on.gameInfoSays = 0;
	EXPECT_FALSE(ComputeLoadStockExtra(on)) << "a mod's GAMEINFO turns it off over the setting";
}

TEST(StockExtras, NeverLoadsForSharewareOrItsSwitches)
{
	StockExtraIn in = Loads(); in.gameInfoSays = 1;
	StockExtraIn s = in; s.shareware = true;
	EXPECT_FALSE(ComputeLoadStockExtra(s));
	s = in; s.noExtras = true;
	EXPECT_FALSE(ComputeLoadStockExtra(s));
	s = in; s.switchedOff = true;
	EXPECT_FALSE(ComputeLoadStockExtra(s));
	s = in; s.dedicated = true; s.shareware = true;
	EXPECT_FALSE(ComputeLoadStockExtra(s)) << "a shareware server loads neither, as no client of it can";
}

TEST(StockExtras, DoomIdFiltersFallBackToTheirOldNames)
{
	EXPECT_EQ("doom.doom2.commercial", ComputeLegacyDoomFilter("doom.id.doom2.commercial"));
	EXPECT_EQ("doom.doom1", ComputeLegacyDoomFilter("doom.id.doom1"));
	EXPECT_EQ("", ComputeLegacyDoomFilter("doom.id"));
	EXPECT_EQ("", ComputeLegacyDoomFilter("doom.freedoom.phase2"));
	EXPECT_EQ("", ComputeLegacyDoomFilter("heretic.heretic"));
}

TEST(StockExtras, ADedicatedServerAlwaysLoadsThemToKnowTheStockChecksums)
{
	StockExtraIn s = Loads(); s.dedicated = true;
	s.autoload = false; s.switchedOff = true; s.noExtras = true; s.gameInfoSays = 0;
	EXPECT_TRUE(ComputeLoadStockExtra(s)) << "the server checks a client's copy against its own, so it reads them whatever the switches say";
}

TEST(StockExtras, KnowsTheStockExtrasByFileNameAlone)
{
	EXPECT_EQ(0, ComputeStockExtraIndex("lights.pk3"));
	EXPECT_EQ(1, ComputeStockExtraIndex("C:/Games/FUA/BrightMaps.PK3"));
	EXPECT_EQ(0, ComputeStockExtraIndex("C:\\Games\\FUA\\lights.pk3"));
	EXPECT_EQ(-1, ComputeStockExtraIndex("mylights.pk3"));
	EXPECT_EQ(-1, ComputeStockExtraIndex("lights.pk3.bak"));
	EXPECT_EQ(-1, ComputeStockExtraIndex(""));
	EXPECT_EQ(2, kStockExtraCount);
}

TEST(StockExtras, AServerAcceptsTheMainLumpsWithAnySubsetOfItsExtrasInOrder)
{
	const std::vector<std::string> all = ComputeStockExtraAuthStrings("M", { "L", "B" });
	ASSERT_EQ(4u, all.size());
	EXPECT_EQ("MLB", all[0]) << "the first is the loader's own, every extra it loaded";
	EXPECT_EQ("MB", all[1]);
	EXPECT_EQ("ML", all[2]);
	EXPECT_EQ("M", all[3]);

	const std::vector<std::string> none = ComputeStockExtraAuthStrings("M", {});
	ASSERT_EQ(1u, none.size());
	EXPECT_EQ("M", none[0]);
}
