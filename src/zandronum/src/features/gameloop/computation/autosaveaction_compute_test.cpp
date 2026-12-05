// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/gameloop/computation/autosaveaction_compute.h"

#include <gtest/gtest.h>

namespace {

// [Doruk-Aksoy] gameaction_t's values for the ones these tests name (d_event.h).
const int kNothing = 0;
const int kNewGame2 = 3;
const int kAutosave = 10;
const int kCompleted = 12;

} // namespace

TEST(AutosaveAction, WithNothingPendingTheAutosaveRuns)
{
	EXPECT_EQ(kAutosave, zx::gameloop::ComputeAutosaveAction(kNothing, kNothing, kAutosave));
}

// [Doruk-Aksoy] A map command in the tic between the level-entry autosave's check and its save was replaced by a save of the level it left (umapinfo on Linux).
TEST(AutosaveAction, APendingMapChangeKeepsItsPlace)
{
	EXPECT_EQ(kNewGame2, zx::gameloop::ComputeAutosaveAction(kNewGame2, kNothing, kAutosave));
	EXPECT_EQ(kCompleted, zx::gameloop::ComputeAutosaveAction(kCompleted, kNothing, kAutosave));
}
