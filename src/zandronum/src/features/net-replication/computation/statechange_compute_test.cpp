// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

#include "features/net-replication/computation/statechange_compute.h"

#include "features/net-snapshot/computation/flags_compute.h"
#include "gtest/gtest.h"

using namespace zx::netreplication;
using namespace zx::netsnapshot;

// [MGOOOOOO] A gate A_UnsetSolid opened stayed solid on every client, as no copy there runs the state.
TEST(ComputeStateChangeTold, WhatAnActionSetOrCleared)
{
	EXPECT_EQ(kToldMF_SOLID, ComputeStateChangeTold(SNAPFW_FLAGS, kToldMF_SOLID | kToldMF_SHOOTABLE, kToldMF_SHOOTABLE, false));
	EXPECT_EQ(kToldMF_SOLID, ComputeStateChangeTold(SNAPFW_FLAGS, 0, kToldMF_SOLID, false));
	EXPECT_EQ(0u, ComputeStateChangeTold(SNAPFW_FLAGS, kToldMF_SOLID, kToldMF_SOLID, false));
	EXPECT_EQ(0x10u, ComputeStateChangeTold(SNAPFW_RENDERFLAGS2, 0x30, 0x20, false));
}

// [MGOOOOOO] The marks A_Chase, A_FaceTarget and the movement code leave, which would send every monster's words each time it looks or shoots.
TEST(ComputeStateChangeTold, NeitherTheEnginesMarksNorAChasingMonsters)
{
	const uint32_t justHit = 0x40, justAttacked = 0x80, inFloat = 0x00200000, inCombat = 0x8000;
	EXPECT_EQ(0u, ComputeStateChangeTold(SNAPFW_FLAGS, justHit | kToldMF_AMBUSH, justAttacked | inFloat | SNAP_MF_INCHASE, false));
	EXPECT_EQ(0u, ComputeStateChangeTold(SNAPFW_FLAGS2, 0, SNAP_MF2_ONMOBJ, false));
	EXPECT_EQ(0u, ComputeStateChangeTold(SNAPFW_FLAGS3, kToldMF3_NOSIGHTCHECK, 0, false));
	EXPECT_EQ(0u, ComputeStateChangeTold(SNAPFW_FLAGS4, 0, inCombat, false));
	EXPECT_EQ(0u, ComputeStateChangeTold(SNAPFW_FLAGS5, 0, kToldMF5_CHASEGOAL, false));
	EXPECT_EQ(0u, ComputeStateChangeTold(SNAPFW_RENDERFLAGS, 0, SNAP_RF_FULLBRIGHT, false));
	EXPECT_EQ(kToldMF_SOLID, ComputeStateChangeTold(SNAPFW_FLAGS, kToldMF_SOLID | kToldMF_AMBUSH, justHit, false));
}

// [MGOOOOOO] A_NoBlocking tells nothing of a corpse, whose copy let go as it died, but a frozen body made solid again is told.
TEST(ComputeStateChangeTold, NotWhatADeathClears)
{
	const uint32_t alive = kToldMF_SOLID | kToldMF_SHOOTABLE | kToldMF_FLOAT | kToldMF_SKULLFLY;
	EXPECT_EQ(0u, ComputeStateChangeTold(SNAPFW_FLAGS, alive, 0, true));
	EXPECT_EQ(kToldMF_SOLID | kToldMF_SHOOTABLE, ComputeStateChangeTold(SNAPFW_FLAGS, 0, kToldMF_SOLID | kToldMF_SHOOTABLE, true));
	EXPECT_EQ(kToldMF_SOLID, ComputeStateChangeTold(SNAPFW_FLAGS2, kToldMF_SOLID, 0, true));
}

// [MGOOOOOO] A chain of states without a tic adds to one row; no change, or an actor no client knows, adds none.
TEST(ComputeAddStateChange, OneRowForAnActorsChain)
{
	std::vector<StateChange> list;
	ComputeAddStateChange(list, 40, 1u << SNAPFW_FLAGS);
	ComputeAddStateChange(list, 40, kChangedHeight);
	ComputeAddStateChange(list, 41, 1u << SNAPFW_FLAGS2);
	ComputeAddStateChange(list, 41, 0);
	ComputeAddStateChange(list, 0, kChangedRadius);
	ComputeAddStateChange(list, 40, kChangedRadius);

	ASSERT_EQ(3u, list.size());
	EXPECT_EQ(40, list[0].netId);
	EXPECT_EQ((1u << SNAPFW_FLAGS) | kChangedHeight, list[0].changed);
	EXPECT_EQ(41, list[1].netId);
	EXPECT_EQ(1u << SNAPFW_FLAGS2, list[1].changed);
	EXPECT_EQ(40, list[2].netId);
	EXPECT_EQ(uint32_t(kChangedRadius), list[2].changed);
}
