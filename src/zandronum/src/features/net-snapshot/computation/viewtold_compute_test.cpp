// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

#include "viewtold_compute.h"
#include <gtest/gtest.h>

using namespace zx::netsnapshot;

static const double FAR2 = kSnapViewMove * kSnapViewMove;

// [MGOOOOOO] The first view goes at once, and so does the first of a new game, whose tics began again.
TEST(SnapshotViewTold, TheFirstViewGoesAtOnce)
{
	EXPECT_TRUE(ComputeViewTold(false, 0, 0.0, 0, 0));
	EXPECT_TRUE(ComputeViewTold(true, -1, 0.0, 0, 0));
}

// [MGOOOOOO] A view that keeps still goes again only at the resend.
TEST(SnapshotViewTold, AStillViewWaitsForTheResend)
{
	EXPECT_FALSE(ComputeViewTold(true, kSnapViewResendTics - 1, FAR2 - 1.0, 0, 0));
	EXPECT_TRUE(ComputeViewTold(true, kSnapViewResendTics, 0.0, 0, 0));
}

// [MGOOOOOO] A moved one goes once the gap has passed, not before.
TEST(SnapshotViewTold, AMovedViewGoesPastTheGap)
{
	EXPECT_FALSE(ComputeViewTold(true, kSnapViewGapTics - 1, FAR2 * 100.0, 0, 0));
	EXPECT_TRUE(ComputeViewTold(true, kSnapViewGapTics, FAR2, 0, 0));
}

// [MGOOOOOO] A turn counts either way round, past the wrap too.
TEST(SnapshotViewTold, ATurnCountsEitherWay)
{
	EXPECT_TRUE(ComputeViewTold(true, kSnapViewGapTics, 0.0, kSnapViewTurn, 0));
	EXPECT_TRUE(ComputeViewTold(true, kSnapViewGapTics, 0.0, 0, kSnapViewTurn));
	EXPECT_FALSE(ComputeViewTold(true, kSnapViewGapTics, 0.0, 0xF8000000u, 0x08000000u));
}

// [MGOOOOOO] The server holds a view past two lost resends, and none that was taken back or came from the tics to come.
TEST(SnapshotViewTold, AViewIsKeptPastTwoLostResends)
{
	EXPECT_TRUE(ComputeViewKept(true, 0));
	EXPECT_TRUE(ComputeViewKept(true, 2 * kSnapViewResendTics));
	EXPECT_FALSE(ComputeViewKept(true, kSnapViewKeepTics + 1));
	EXPECT_FALSE(ComputeViewKept(true, -1));
	EXPECT_FALSE(ComputeViewKept(false, 0));
}

// [MGOOOOOO] A living player's word for where it looks from never counts, only whom the server lets it watch.
TEST(SnapshotViewTold, ALivingPlayerCannotNameAPlace)
{
	EXPECT_EQ(SNAPEYES_OWN, ComputeEyes(true, false, false, false));
	EXPECT_EQ(SNAPEYES_WATCHED, ComputeEyes(true, false, false, true));
}

// [MGOOOOOO] A spectator's does and a dead player's does, whomever they watch.
TEST(SnapshotViewTold, ASpectatorAndTheDeadLookFromWhereTheySay)
{
	for (bool mayWatch : { false, true })
	{
		EXPECT_EQ(SNAPEYES_TOLD, ComputeEyes(true, true, false, mayWatch));
		EXPECT_EQ(SNAPEYES_TOLD, ComputeEyes(true, false, true, mayWatch));
	}
}

// [MGOOOOOO] One who told nothing, or that it is back in its own body, looks from its own camera.
TEST(SnapshotViewTold, NothingToldIsTheOwnCamera)
{
	EXPECT_EQ(SNAPEYES_OWN, ComputeEyes(false, true, true, true));
	EXPECT_EQ(SNAPEYES_OWN, ComputeEyes(false, false, false, true));
}
