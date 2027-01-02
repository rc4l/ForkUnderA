// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/controls-search/computation/menusearch_compute.h"

#include <gtest/gtest.h>

#include <cstddef>
#include <string>
#include <vector>

namespace
{

using zx::ControlRow;
using zx::ControlRowKind;
using zx::MenuHit;
using zx::MenuHitKind;
using zx::SearchMenu;

ControlRow Item(const std::string &label, const std::string &command = std::string())
{
	return ControlRow(ControlRowKind::Item, label, command);
}

ControlRow Heading(const std::string &label)
{
	return ControlRow(ControlRowKind::Heading, label);
}

ControlRow Spacer()
{
	return ControlRow(ControlRowKind::Spacer, " ");
}

// [Doruk-Aksoy] A hit list written as "G" for a gap, "T<menu>" for a title and "<menu>.<row>" for a row.
std::string Shown(const std::vector<MenuHit> &hits)
{
	std::string out;
	for (size_t i = 0; i < hits.size(); ++i)
	{
		if (!out.empty())
			out += ' ';
		if (hits[i].kind == MenuHitKind::Gap)
			out += 'G';
		else if (hits[i].kind == MenuHitKind::Title)
			out += 'T' + std::to_string(hits[i].menu);
		else
			out += std::to_string(hits[i].menu) + '.' + std::to_string(hits[i].row);
	}
	return out;
}

TEST(MenuWalk, VisitsEachReachableMenuOnceDepthFirst)
{
	// [Doruk-Aksoy] 0 leads to 1 and 3, 1 to 2 and back to 0, 3 to 2 again; 4 is unreachable.
	const std::vector<std::vector<int>> links = { { 1, 3 }, { 2, 0 }, {}, { 2 }, { 0 } };
	EXPECT_EQ((std::vector<int>{ 0, 1, 2, 3 }), zx::ComputeMenuWalk(links, 0));
	EXPECT_EQ((std::vector<int>{ 4, 0, 1, 2, 3 }), zx::ComputeMenuWalk(links, 4));
}

TEST(MenuWalk, AMenuQueuedTwiceIsVisitedOnce)
{
	// [Doruk-Aksoy] 0 queues 1 and 2, then 1 queues 2 again before the first 2 is reached.
	const std::vector<std::vector<int>> links = { { 1, 2 }, { 2 }, {} };
	EXPECT_EQ((std::vector<int>{ 0, 1, 2 }), zx::ComputeMenuWalk(links, 0));
}

TEST(MenuWalk, LinksOutOfRangeAreSkipped)
{
	const std::vector<std::vector<int>> links = { { -1, 7, 1 }, {} };
	EXPECT_EQ((std::vector<int>{ 0, 1 }), zx::ComputeMenuWalk(links, 0));
}

TEST(MenuWalk, AStartOutOfRangeWalksNothing)
{
	const std::vector<std::vector<int>> links = { {} };
	EXPECT_TRUE(zx::ComputeMenuWalk(links, -1).empty());
	EXPECT_TRUE(zx::ComputeMenuWalk(links, 1).empty());
	EXPECT_TRUE(zx::ComputeMenuWalk(std::vector<std::vector<int>>(), 0).empty());
}

TEST(MenuSearchable, StockAndDrawOnlyClassesAreWalked)
{
	EXPECT_TRUE(zx::ComputeMenuSearchable("", false, false, "SoundOptions"));
	EXPECT_TRUE(zx::ComputeMenuSearchable("GameplayMenu", false, false, "GameplayOptions"));
	EXPECT_TRUE(zx::ComputeMenuSearchable("compatibilitymenu", false, false, "CompatibilityOptions"));
	EXPECT_TRUE(zx::ComputeMenuSearchable("FUAControlsMenu", false, false, "CustomizeControls"));
	EXPECT_TRUE(zx::ComputeMenuSearchable("FUAOptionsSearchMenu", false, false, "OptionsMenu"));
}

TEST(MenuSearchable, OtherClassesAreNotWalked)
{
	EXPECT_FALSE(zx::ComputeMenuSearchable("VideoModeMenu", false, false, "VideoModeMenu"));
	EXPECT_FALSE(zx::ComputeMenuSearchable("GameplayMenuX", false, false, "X"));
	EXPECT_FALSE(zx::ComputeMenuSearchable("Gameplay", false, false, "X"));
}

TEST(MenuSearchable, GatedAndRebuiltMenusAreNotWalked)
{
	EXPECT_FALSE(zx::ComputeMenuSearchable("", true, false, "ZA_CallVote"));
	EXPECT_FALSE(zx::ComputeMenuSearchable("", false, true, "ZA_ServerSetupMenu"));
	EXPECT_FALSE(zx::ComputeMenuSearchable("", false, false, "JoystickOptions"));
	EXPECT_FALSE(zx::ComputeMenuSearchable("", false, false, "joystickoptions"));
	EXPECT_TRUE(zx::ComputeMenuSearchable("", false, false, "JoystickOption"));
	EXPECT_TRUE(zx::ComputeMenuSearchable("", false, false, "JoystickOptionsMore"));
}

std::vector<SearchMenu> Menus()
{
	std::vector<SearchMenu> menus(3);
	menus[0].title = "OPTIONS";
	menus[0].rows = { Item("Sound Options", "SoundOptions"), Item("Display Options", "VideoOptions") };
	menus[1].title = "SOUND OPTIONS";
	menus[1].rows = { Spacer(), Item("Sounds volume", "snd_sfxvolume"), Item("Music volume", "snd_musicvolume"), Spacer(),
		Heading("Advanced"), Item("Sample rate", "snd_samplerate"), Spacer() };
	menus[2].title = "DISPLAY OPTIONS";
	menus[2].rows = { Item("Field of view", "fov"), Heading("Volume knobs"), Item("Gamma", "gamma") };
	return menus;
}

TEST(MenuSearch, ABlankSearchShowsNothing)
{
	EXPECT_TRUE(zx::ComputeMenuSearch(Menus(), "").empty());
	EXPECT_TRUE(zx::ComputeMenuSearch(Menus(), " \t").empty());
}

TEST(MenuSearch, MatchesStandUnderTheirMenusTitleWithAGapBetweenMenus)
{
	// [Doruk-Aksoy] Two volume rows in Sound, and Display's section whose heading matches.
	EXPECT_EQ("T1 1.1 1.2 G T2 2.1 2.2", Shown(zx::ComputeMenuSearch(Menus(), "volume")));
}

TEST(MenuSearch, ACommandOrCvarFindsItsRow)
{
	EXPECT_EQ("T2 2.0", Shown(zx::ComputeMenuSearch(Menus(), "fov")));
	EXPECT_EQ("T1 1.4 1.5", Shown(zx::ComputeMenuSearch(Menus(), "snd_sample*")));
}

TEST(MenuSearch, AMatchingTitleShowsTheWholeMenuWithoutItsEndBlanks)
{
	// [Doruk-Aksoy] The Options row linking to Sound matches too, ahead of the Sound menu itself.
	EXPECT_EQ("T0 0.0 G T1 1.1 1.2 1.3 1.4 1.5", Shown(zx::ComputeMenuSearch(Menus(), "sound")));
}

TEST(MenuSearch, AMatchingTitleOverAnEmptyMenuShowsNothing)
{
	std::vector<SearchMenu> menus(2);
	menus[0].title = "Empty one";
	menus[0].rows = { Spacer() };
	menus[1].title = "Full";
	menus[1].rows = { Item("one thing") };
	EXPECT_EQ("T1 1.0", Shown(zx::ComputeMenuSearch(menus, "one")));
}

TEST(MenuSearch, NothingFoundShowsNothing)
{
	EXPECT_TRUE(zx::ComputeMenuSearch(Menus(), "zzz").empty());
}

// [Doruk-Aksoy] A 1280-pixel screen at clean scale 3: 426 clean pixels wide, its middle at 640.
const int kScreen = 1280, kClean = 426, kScale = 3;

TEST(MenuSearch, ARowOfANarrowMenuEndsAtTheColumn)
{
	EXPECT_EQ(640, zx::ComputeMenuSearchRowIndent(640, 160, kScreen, kClean, kScale));
	EXPECT_EQ(700, zx::ComputeMenuSearchRowIndent(700, 160, kScreen, kClean, kScale));
	EXPECT_EQ(640, zx::ComputeMenuSearchRowIndent(640, 0, kScreen, kClean, kScale));
}

TEST(MenuSearch, ARowWithALongLabelEndsWhereTheLabelFits)
{
	// [Doruk-Aksoy] 261 + 40 - 213 = 88 clean pixels past the middle.
	EXPECT_EQ(640 + 88 * kScale, zx::ComputeMenuSearchRowIndent(640, 261, kScreen, kClean, kScale));
	EXPECT_EQ(640 + 89 * kScale, zx::ComputeMenuSearchRowIndent(640, 262, kScreen, kClean, kScale));
	// [Doruk-Aksoy] Never past 40 clean pixels from the right edge.
	EXPECT_EQ(kScreen - 40 * kScale, zx::ComputeMenuSearchRowIndent(640, 2000, kScreen, kClean, kScale));
}

} // namespace

TEST(SearchCompletion, FirstWordThatGoesOn)
{
	std::vector<zx::ControlRow> rows;
	rows.push_back(zx::ControlRow(zx::ControlRowKind::Item, "Revolve", "snd_revolve"));
	rows.push_back(zx::ControlRow(zx::ControlRowKind::Item, "Sounds volume", "snd_sfxvolume"));
	rows.push_back(zx::ControlRow(zx::ControlRowKind::Item, "Volume model", "adl_volume"));

	EXPECT_EQ("ume", zx::ComputeSearchCompletion(rows, "vol"));
	EXPECT_EQ("ume", zx::ComputeSearchCompletion(rows, "  VOL"));
	EXPECT_EQ("model", zx::ComputeSearchCompletion(rows, "volume "));
	EXPECT_EQ("ds", zx::ComputeSearchCompletion(rows, "soun"));
	EXPECT_EQ("evolve", zx::ComputeSearchCompletion(rows, "snd_r"));
	EXPECT_EQ("fxvolume", zx::ComputeSearchCompletion(rows, "snd_s"));
}

TEST(SearchCompletion, NothingToAdd)
{
	const std::vector<zx::ControlRow> rows(1, zx::ControlRow(zx::ControlRowKind::Item, "Sounds volume", "snd_sfxvolume"));
	EXPECT_EQ("", zx::ComputeSearchCompletion(rows, ""));
	EXPECT_EQ("", zx::ComputeSearchCompletion(rows, "   "));
	EXPECT_EQ("", zx::ComputeSearchCompletion(rows, "volume"));
	EXPECT_EQ("", zx::ComputeSearchCompletion(rows, "sounds"));
	EXPECT_EQ("", zx::ComputeSearchCompletion(rows, "olume"));
	EXPECT_EQ("", zx::ComputeSearchCompletion(rows, "vol*"));
	EXPECT_EQ("", zx::ComputeSearchCompletion(std::vector<zx::ControlRow>(), "vol"));
}

TEST(SearchSpans, KeepsToTheScreen)
{
	const zx::SearchSpan wide = zx::ComputeSearchSpan(960, 1016, 1920, 4);
	EXPECT_EQ(200, wide.left);
	EXPECT_EQ(1776, wide.right);

	const zx::SearchSpan narrow = zx::ComputeSearchSpan(160, 174, 320, 1);
	EXPECT_EQ(6, narrow.left);
	EXPECT_EQ(306, narrow.right);
}
