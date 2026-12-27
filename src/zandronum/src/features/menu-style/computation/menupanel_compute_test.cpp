// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "gtest/gtest.h"
#include "features/menu-style/computation/menupanel_compute.h"

TEST(MenuPanel, TheDefaultCardIsTheOneThePromptsShippedWith)
{
	const zx::MenuPanelLook look = zx::ComputeDefaultMenuPanelLook();

	EXPECT_EQ(look.top.r, 26);
	EXPECT_EQ(look.top.g, 28);
	EXPECT_EQ(look.top.b, 40);
	EXPECT_EQ(look.top.a, 236);
	EXPECT_EQ(look.bottom.r, 8);
	EXPECT_EQ(look.bottom.g, 9);
	EXPECT_EQ(look.bottom.b, 15);
	EXPECT_EQ(look.bottom.a, 248);
	EXPECT_EQ(look.text, "White");
}
