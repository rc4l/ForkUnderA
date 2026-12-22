// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "gtest/gtest.h"
#include "features/global-header/computation/menuaction_compute.h"

#include <vector>

using zx::ComputeMenuActionFromName;
using zx::ComputeMenuActionShown;
using zx::MenuAction;

TEST(MenuAction, TheReservedNamesAreFoundWhateverTheirCase)
{
	EXPECT_EQ(ComputeMenuActionFromName("fua_PlayOnline"), MenuAction::PlayOnline);
	EXPECT_EQ(ComputeMenuActionFromName("FUA_CONTINUE"), MenuAction::Continue);
	EXPECT_EQ(ComputeMenuActionFromName("fua_disconnect"), MenuAction::Disconnect);
}

TEST(MenuAction, OtherNamesAreNotActions)
{
	EXPECT_EQ(ComputeMenuActionFromName(nullptr), MenuAction::None);
	EXPECT_EQ(ComputeMenuActionFromName(""), MenuAction::None);
	EXPECT_EQ(ComputeMenuActionFromName("MainMenu"), MenuAction::None);
	EXPECT_EQ(ComputeMenuActionFromName("fua_Continu"), MenuAction::None);
	EXPECT_EQ(ComputeMenuActionFromName("fua_ContinueX"), MenuAction::None);
	EXPECT_EQ(ComputeMenuActionFromName("ZA_Browser"), MenuAction::None);
}

TEST(MenuAction, ContinueAndDisconnectShowOnlyInTheirOwnMode)
{
	EXPECT_TRUE(ComputeMenuActionShown(MenuAction::Continue, true, false));
	EXPECT_FALSE(ComputeMenuActionShown(MenuAction::Continue, true, true));
	EXPECT_FALSE(ComputeMenuActionShown(MenuAction::Continue, false, false));

	EXPECT_TRUE(ComputeMenuActionShown(MenuAction::Disconnect, true, true));
	EXPECT_FALSE(ComputeMenuActionShown(MenuAction::Disconnect, true, false));
	EXPECT_FALSE(ComputeMenuActionShown(MenuAction::Disconnect, false, true));
}

TEST(MenuAction, PlayOnlineAndOtherItemsAreAlwaysShown)
{
	EXPECT_TRUE(ComputeMenuActionShown(MenuAction::PlayOnline, false, false));
	EXPECT_TRUE(ComputeMenuActionShown(MenuAction::None, false, true));
}

TEST(MenuAction, TheCursorMovesToTheNextSelectableItemWrapping)
{
	using zx::ComputeSelectableFrom;
	const bool rows[] = { true, false, false, true, false };

	EXPECT_EQ(ComputeSelectableFrom(rows, 5, 0), 0);
	EXPECT_EQ(ComputeSelectableFrom(rows, 5, 1), 3);
	EXPECT_EQ(ComputeSelectableFrom(rows, 5, 4), 0);

	const bool none[] = { false, false };
	EXPECT_EQ(ComputeSelectableFrom(none, 2, 1), 1);
}

TEST(MenuAction, NoSelectionOrNoRowsLeavesTheCursorAlone)
{
	using zx::ComputeSelectableFrom;
	const bool rows[] = { false, true };

	EXPECT_EQ(ComputeSelectableFrom(rows, 2, -1), -1);
	EXPECT_EQ(ComputeSelectableFrom(rows, 2, 2), 2);
	EXPECT_EQ(ComputeSelectableFrom(nullptr, 0, 0), 0);
}

namespace
{

using zx::MenuRowInfo;
using zx::MenuSlot;

// [Doruk-Aksoy] Doom's main menu: the M_DOOM logo, then five rows 16 apart from y 72.
std::vector<MenuRowInfo> DoomMenu()
{
	std::vector<MenuRowInfo> m = { { 2, false, MenuAction::None } };
	for (int i = 0; i < 5; ++i)
		m.push_back({ 72 + 16 * i, true, MenuAction::None });
	return m;
}

} // namespace

TEST(MenuAction, TheHiddenBarsTabsJoinTheMainMenuAroundItsFirstRow)
{
	const std::vector<MenuSlot> s = zx::ComputeHeaderMenuSlots(false, DoomMenu(), 16);
	ASSERT_EQ(s.size(), 9u);
	EXPECT_EQ(s[0].source, 0);
	EXPECT_EQ(s[0].y, 2);
	EXPECT_EQ(s[1].added, MenuAction::Continue);
	EXPECT_EQ(s[1].y, 72);
	EXPECT_EQ(s[2].added, MenuAction::Disconnect);
	EXPECT_EQ(s[2].y, 88);
	EXPECT_EQ(s[3].source, 1);
	EXPECT_EQ(s[3].y, 104);
	EXPECT_EQ(s[4].source, -1);
	EXPECT_EQ(s[4].added, MenuAction::PlayOnline);
	EXPECT_EQ(s[4].y, 120);
	EXPECT_EQ(s[5].source, 2);
	EXPECT_EQ(s[5].y, 136);
	EXPECT_EQ(s[8].source, 5);
	EXPECT_EQ(s[8].y, 184);
}

TEST(MenuAction, StaticsBelowTheRowsStayAndOneRowUsesTheLineSpacing)
{
	const std::vector<MenuRowInfo> m = { { 50, true, MenuAction::None }, { 190, false, MenuAction::None } };
	const std::vector<MenuSlot> s = zx::ComputeHeaderMenuSlots(false, m, 20);
	ASSERT_EQ(s.size(), 5u);
	EXPECT_EQ(s[0].y, 50);
	EXPECT_EQ(s[1].y, 70);
	EXPECT_EQ(s[2].y, 90);
	EXPECT_EQ(s[3].y, 110);
	EXPECT_EQ(s[4].source, 1);
	EXPECT_EQ(s[4].y, 190);
}

TEST(MenuAction, NothingIsAddedWithTheBarShownTheTabsPlacedNoRowsOrNoSpacing)
{
	EXPECT_TRUE(zx::ComputeHeaderMenuSlots(true, DoomMenu(), 16).empty());
	std::vector<MenuRowInfo> placed = DoomMenu();
	placed.push_back({ 152, true, MenuAction::Continue });
	EXPECT_TRUE(zx::ComputeHeaderMenuSlots(false, placed, 16).empty());
	EXPECT_TRUE(zx::ComputeHeaderMenuSlots(false, { { 2, false, MenuAction::None } }, 16).empty());
	EXPECT_TRUE(zx::ComputeHeaderMenuSlots(false, { { 50, true, MenuAction::None }, { 50, true, MenuAction::None } }, 0).empty());
}

TEST(MenuAction, RowsBelowAHiddenRowCloseItsGap)
{
	const std::vector<MenuRowInfo> m = { { 2, false, MenuAction::None }, { 72, true, MenuAction::Continue }, { 88, true, MenuAction::Disconnect },
		{ 104, true, MenuAction::None }, { 120, true, MenuAction::None }, { 190, false, MenuAction::None } };
	EXPECT_EQ(zx::ComputeCollapsedRowShifts(m, { false, true, true, false, false, false }), (std::vector<int>{ 0, 0, 16, 32, 32, 0 }));
	EXPECT_EQ(zx::ComputeCollapsedRowShifts(m, { false, false, true, false, false, false }), (std::vector<int>{ 0, 0, 0, 16, 16, 0 }));
	EXPECT_EQ(zx::ComputeCollapsedRowShifts(m, { false, false, false, false, true, false }), (std::vector<int>{ 0, 0, 0, 0, 0, 0 }));
	EXPECT_EQ(zx::ComputeCollapsedRowShifts(m, {}), (std::vector<int>{ 0, 0, 0, 0, 0, 0 }));
}

TEST(MenuAction, AHotkeyIsTheLabelsFirstFreeLetter)
{
	EXPECT_EQ(zx::ComputeFreeHotkey("Play Online!", "nolsq"), 'p');
	EXPECT_EQ(zx::ComputeFreeHotkey("Continue", "cnolsq"), 't');
	EXPECT_EQ(zx::ComputeFreeHotkey("1 Up", NULL), 'u');
	EXPECT_EQ(zx::ComputeFreeHotkey("Net", "net"), 0);
	EXPECT_EQ(zx::ComputeFreeHotkey(NULL, ""), 0);
}
