// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include "computation/intermissionscreen_compute.h"

namespace {

// [Doruk-Aksoy] wi_stuff.cpp's states: NoState, StatCount, ShowNextLoc and LeavingIntermission.
enum { kNoState = -1, kStatCount, kShowNextLoc, kLeaving };

}

TEST(IntermissionScreen, EachStateDrawsItsOwnScreen)
{
	EXPECT_EQ(zx::ComputeIntermissionScreen(kStatCount, kLeaving, kLeaving), kStatCount);
	EXPECT_EQ(zx::ComputeIntermissionScreen(kShowNextLoc, kStatCount, kLeaving), kShowNextLoc);
	EXPECT_EQ(zx::ComputeIntermissionScreen(kNoState, kStatCount, kLeaving), kNoState);
}

TEST(IntermissionScreen, LeavingKeepsTheLastScreenForTheNextMapsWipe)
{
	EXPECT_EQ(zx::ComputeIntermissionScreen(kLeaving, kNoState, kLeaving), kNoState);
	EXPECT_EQ(zx::ComputeIntermissionScreen(kLeaving, kStatCount, kLeaving), kStatCount);
	EXPECT_EQ(zx::ComputeIntermissionScreen(kLeaving, kShowNextLoc, kLeaving), kShowNextLoc);
}

TEST(IntermissionScreen, LeavingBeforeAnyScreenWasDrawnDrawsNothing)
{
	EXPECT_EQ(zx::ComputeIntermissionScreen(kLeaving, kLeaving, kLeaving), kLeaving);
}
