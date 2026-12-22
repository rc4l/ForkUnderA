// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "gtest/gtest.h"
#include "features/global-header/computation/menuaction_compute.h"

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
