// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include "features/subtic/computation/told_compute.h"
#include "features/subtic/computation/subtic_compute.h"

using namespace zx::subtic;

namespace {
void Fill(int32_t v[PHASE_Count], int32_t value)
{
	for (int p = 0; p < PHASE_Count; p++)
		v[p] = value;
}
}

TEST(SubTicTold, PhaseBitsCoverOnePhaseEveryPhaseOrNone)
{
	EXPECT_EQ(1u << PHASE_Fire, ComputePhaseBits(PHASE_Fire));
	EXPECT_EQ(kAllPhaseBits, ComputePhaseBits(PHASE_All));
	EXPECT_EQ(0x7FFFFFFFu, kAllPhaseBits) << "31 phases, the wire's phase mask";
	EXPECT_EQ(0u, ComputePhaseBits(PHASE_Count));
}

TEST(SubTicTold, AFrameMarksItsPhaseAndAScriptClearsTheMark)
{
	const uint32_t ready = 1u << PHASE_Ready, fire = 1u << PHASE_Fire;
	EXPECT_EQ(ready | fire, ComputeFrameSetAfter(ready, PHASE_Fire, false));
	EXPECT_EQ(ready, ComputeFrameSetAfter(ready | fire, PHASE_Fire, true));
	EXPECT_EQ(0u, ComputeFrameSetAfter(ready | fire, PHASE_All, true));
	EXPECT_EQ(kAllPhaseBits, ComputeFrameSetAfter(0, PHASE_All, false));
	EXPECT_EQ(ready, ComputeToldAfterOwnSet(ready | fire, PHASE_Fire));
}

TEST(SubTicTold, AScriptsValueIsTakenAndAFramesOnlyWhereNoOwnFrameSetIt)
{
	int32_t own[PHASE_Count], told[PHASE_Count];
	Fill(own, kOne);
	Fill(told, kOne);
	told[PHASE_Ready] = kOne / 2;
	told[PHASE_Fire] = kOne / 2;
	own[PHASE_Fire] = kOne;
	const uint32_t ready = 1u << PHASE_Ready, fire = 1u << PHASE_Fire;
	uint32_t held = 0;
	const TimingTold block = { told, ready | fire, fire };
	EXPECT_TRUE(ComputeTakeTold(own, held, fire, block, kOne));
	EXPECT_EQ(kOne / 2, own[PHASE_Ready]) << "the script's Ready is the server's word";
	EXPECT_EQ(kOne, own[PHASE_Fire]) << "the client's own frame set its Fire later than the server's frame";
	EXPECT_EQ(ready, held);

	Fill(own, kOne);
	held = 0;
	EXPECT_TRUE(ComputeTakeTold(own, held, 0, block, kOne));
	EXPECT_EQ(kOne / 2, own[PHASE_Fire]) << "a mirror or a late joiner, whose frames set nothing, takes the frame's value";
	EXPECT_EQ(ready | fire, held);
}

TEST(SubTicTold, APhaseNoLongerToldGoesBackOnlyWhereTheServerToldIt)
{
	int32_t own[PHASE_Count];
	Fill(own, kOne);
	own[PHASE_Ready] = kOne / 2;
	own[PHASE_Fire] = kOne * 2;
	uint32_t held = 1u << PHASE_Ready;
	const TimingTold none = { nullptr, 0, 0 };
	EXPECT_TRUE(ComputeTakeTold(own, held, 0, none, kOne));
	EXPECT_EQ(kOne, own[PHASE_Ready]);
	EXPECT_EQ(kOne * 2, own[PHASE_Fire]) << "a value the client set itself stays";
	EXPECT_EQ(0u, held);
	own[PHASE_Fire] = kOne;
	EXPECT_FALSE(ComputeTakeTold(own, held, 0, none, kOne));
	const TimingTold noValues = { nullptr, 1u << PHASE_See, 0 };
	EXPECT_FALSE(ComputeTakeTold(own, held, 0, noValues, kOne)) << "a block naming phases without values takes none";
}
