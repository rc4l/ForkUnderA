// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>

#include "features/net-replication/computation/heldstate_compute.h"

using namespace zx::netreplication;

namespace {

int A, B, C;

bool Same(const HeldList &got, const HeldList &want)
{
	if (got.size() != want.size()) return false;
	for (size_t i = 0; i < got.size(); i++)
		if (got[i].type != want[i].type || got[i].amount != want[i].amount) return false;
	return true;
}

} // namespace

// [rc4l] trial_inventory's player kept a token count and a badge that a server script changed and destroyed.
TEST(ComputeHeldSends, AChangedAmountAndAGoneItem)
{
	EXPECT_TRUE(Same(ComputeHeldSends({ { &A, 5 }, { &B, 1 } }, { { &A, 2 } }), { { &A, 2 }, { &B, 0 } }));
}

TEST(ComputeHeldSends, NothingForTheSameAmountsOrAnUntoldType)
{
	EXPECT_TRUE(ComputeHeldSends({ { &A, 5 } }, { { &A, 5 }, { &B, 3 } }).empty());
	EXPECT_TRUE(ComputeHeldSends({ { &A, 0 } }, {}).empty());
	EXPECT_TRUE(ComputeHeldSends({}, { { &A, 1 } }).empty());
}

TEST(ComputeHeldSends, TheFirstItemOfATypeCounts)
{
	EXPECT_TRUE(Same(ComputeHeldSends({ { &A, 5 } }, { { &A, 4 }, { &A, 9 } }), { { &A, 4 } }));
}

// [rc4l] A shot the player's client fired itself moves what it was told by the shot, so a script's earlier change still goes out.
TEST(ComputeAbsorbRun, ATypeMovesByTheRunsChange)
{
	HeldList told = { { &A, 20 } };
	ComputeAbsorbRun(told, { { &A, 50 } }, { { &A, 49 } });
	EXPECT_TRUE(Same(told, { { &A, 19 } }));
	EXPECT_TRUE(Same(ComputeHeldSends(told, { { &A, 49 } }), { { &A, 49 } }));
}

TEST(ComputeAbsorbRun, ATakenTypeIsGoneAndAGivenOneHeld)
{
	HeldList told = { { &A, 3 }, { &B, 1 } };
	ComputeAbsorbRun(told, { { &A, 3 }, { &B, 1 } }, { { &B, 1 }, { &C, 4 } });
	EXPECT_TRUE(Same(told, { { &B, 1 }, { &C, 4 } }));
}

TEST(ComputeAbsorbRun, AGivenTypeAlreadyToldTakesItsAmount)
{
	HeldList told = { { &C, 1 } };
	ComputeAbsorbRun(told, {}, { { &C, 4 } });
	EXPECT_TRUE(Same(told, { { &C, 4 } }));
}

TEST(ComputeAbsorbRun, AnUntoldTypeTheRunChangedStaysUntold)
{
	HeldList told;
	ComputeAbsorbRun(told, { { &A, 3 } }, { { &A, 2 } });
	EXPECT_TRUE(told.empty());
}

TEST(ComputeNoteHeld, AToldTypeTakesTheAmount)
{
	HeldList told = { { &A, 5 } };
	ComputeNoteHeld(told, &A, 7);
	EXPECT_TRUE(Same(told, { { &A, 7 } }));
}

// [rc4l] A script gave 2 kits and used one in the same tic, and clients kept the 2 they were told of.
TEST(ComputeNoteHeld, ATypeGivenAndChangedInOneTicIsSentItsNewAmount)
{
	HeldList told = { { &A, 5 } };
	ComputeNoteHeld(told, &B, 2);
	EXPECT_TRUE(Same(told, { { &A, 5 }, { &B, 2 } }));
	EXPECT_TRUE(Same(ComputeHeldSends(told, { { &A, 5 }, { &B, 1 } }), { { &B, 1 } }));
}
