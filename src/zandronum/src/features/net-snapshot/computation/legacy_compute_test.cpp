// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>
#include "legacy_compute.h"

using namespace zx::netsnapshot;

// [Doruk-Aksoy] A drop that stops in the tic it spawns was never carried, so its client copy is told its frame as stock tells it.
TEST(SnapshotLegacy, AnUncarriedActorWhoseSpawnWentLegacyIsToldItsAnimation)
{
	EXPECT_TRUE(ComputeAnimGoesBeforeCarry(true, false));
}

// [Doruk-Aksoy] Once a capture carried it, its mirror shows the animation and the command stays suppressed.
TEST(SnapshotLegacy, ACarriedActorsAnimationStaysSuppressed)
{
	EXPECT_FALSE(ComputeAnimGoesBeforeCarry(true, true));
}

// [Doruk-Aksoy] At level 3 the client has no copy to tell, so nothing goes whether carried or not.
TEST(SnapshotLegacy, AnActorWhoseSpawnWasSuppressedIsToldNothing)
{
	EXPECT_FALSE(ComputeAnimGoesBeforeCarry(false, false));
	EXPECT_FALSE(ComputeAnimGoesBeforeCarry(false, true));
}

// [Doruk-Aksoy] Below level 3 the hidden legacy copy counts, so a mirror counting too doubled every map's total (MAP01 51, a client 102).
TEST(SnapshotLegacy, AMirrorBesideALegacyCopyLeavesTheTotalsAlone)
{
	EXPECT_FALSE(ComputeMirrorCountsTotals(2, 3));
	EXPECT_FALSE(ComputeMirrorCountsTotals(0, 3));
}

// [Doruk-Aksoy] At level 3 the mirror is the only copy, so it counts.
TEST(SnapshotLegacy, AMirrorWithNoLegacyCopyCounts)
{
	EXPECT_TRUE(ComputeMirrorCountsTotals(3, 3));
}

// [Doruk-Aksoy] A rocket fired point-blank dies before any capture carries it, so its client explodes it and played the sound the server also sent, twice as loud.
TEST(SnapshotLegacy, AnActorToldItsAnimationPlaysItsOwnSounds)
{
	EXPECT_FALSE(ComputeSoundsGoAsEvents(true, true, false));
}

// [Doruk-Aksoy] Once its animation goes in the snapshot, its sounds go as events.
TEST(SnapshotLegacy, ACarriedActorsSoundsGoAsEvents)
{
	EXPECT_TRUE(ComputeSoundsGoAsEvents(true, true, true));
}

// [Doruk-Aksoy] Sound events off, or an actor with no net id, leaves stock's sends.
TEST(SnapshotLegacy, NoEventsOffOrWithoutANetID)
{
	EXPECT_FALSE(ComputeSoundsGoAsEvents(false, true, true));
	EXPECT_FALSE(ComputeSoundsGoAsEvents(true, false, true));
}
