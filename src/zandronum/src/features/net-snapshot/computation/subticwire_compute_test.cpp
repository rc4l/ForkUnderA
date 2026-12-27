// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/net-snapshot/computation/subticwire_compute.h"
#include "features/subtic/computation/subtic_compute.h"

#include <gtest/gtest.h>
#include <cstdint>
#include <cstring>

using namespace zx::subtic;
using namespace zx::netsnapshot;

// [Doruk-Aksoy] A record's phase travels plus one, an untracked actor's past the last phase, and comes back the same.
TEST(SnapshotSubTicWire, ARecordsPhaseTravelsPlusOneAndComesBack)
{
	EXPECT_EQ(1, ComputeWirePhase(true, PHASE_None));
	EXPECT_EQ(PHASE_Fire + 1, ComputeWirePhase(true, PHASE_Fire));
	EXPECT_EQ(PHASE_Count + 1, ComputeWirePhase(false, PHASE_Fire)) << "untracked";
	EXPECT_EQ(PHASE_Count + 1, ComputeWirePhase(true, 200)) << "a phase out of range";
	EXPECT_EQ(PHASE_Fire, ComputeToldPhase(ComputeWirePhase(true, PHASE_Fire)));
	EXPECT_EQ(PHASE_User4, ComputeToldPhase(PHASE_User4 + 1));
	EXPECT_EQ(PHASE_None, ComputeToldPhase(1));
	EXPECT_EQ(kWireUntracked, ComputeToldPhase(ComputeWirePhase(false, 0)));
	EXPECT_EQ(kWireUntracked, ComputeToldPhase(0)) << "none told";
	EXPECT_EQ(kWireUntracked, ComputeToldPhase(255));
}

// [Doruk-Aksoy] A carry travels in 1/256 tic, and a mirror whose exact carry rounds to the told one keeps it.
TEST(SnapshotSubTicWire, ACarryTravelsIn256thsAndAnAgreeingMirrorKeepsItsOwn)
{
	EXPECT_EQ(0, ComputeWireCarry(0));
	EXPECT_EQ(0x80, ComputeWireCarry(kOne / 2));
	EXPECT_EQ(0xFF, ComputeWireCarry(kOne - 1));
	EXPECT_EQ(0, ComputeWireCarry(kOne)) << "a carry out of range is none";
	EXPECT_EQ(0, ComputeWireCarry(-5));
	EXPECT_EQ(kOne / 2, ComputeToldCarry(0x80));
	EXPECT_FALSE(ComputeCarryOffTold(kOne / 2 + 0x7F, 0x80));
	EXPECT_TRUE(ComputeCarryOffTold(kOne / 2 + 0x100, 0x80));
	EXPECT_TRUE(ComputeCarryOffTold(0, 0x01));
}

// [Doruk-Aksoy] A block sets each phase off neutral, none for no values, and a told one comes back sanitised with the rest neutral.
TEST(SnapshotSubTicWire, OwnValuesTravelAsTheirOffNeutralPhasesAndComeBackSanitised)
{
	EXPECT_EQ(0u, ComputePhaseValuesOf(nullptr, kOne).set);
	int32_t speeds[PHASE_Count];
	for (int p = 0; p < PHASE_Count; p++)
		speeds[p] = kOne;
	speeds[PHASE_Fire] = kOne * 2;
	speeds[PHASE_User4] = kOne / 2;
	const SnapPhaseValues v = ComputePhaseValuesOf(speeds, kOne);
	EXPECT_EQ((1u << PHASE_Fire) | (1u << PHASE_User4), v.set);
	EXPECT_EQ(kOne * 2, v.v[PHASE_Fire]);
	EXPECT_EQ(0, v.v[PHASE_See]) << "an unset phase is left at 0";

	SnapPhaseValues told = v;
	told.v[PHASE_User4] = 1;
	int32_t back[PHASE_Count];
	ASSERT_TRUE(ComputeSpeedsFromWire(told, back));
	EXPECT_EQ(kOne * 2, back[PHASE_Fire]);
	EXPECT_EQ(kMinFactor, back[PHASE_User4]) << "clamped as a save's";
	EXPECT_EQ(kOne, back[PHASE_See]);
	SnapPhaseValues neutral = v;
	neutral.v[PHASE_Fire] = kOne;
	neutral.v[PHASE_User4] = kOne;
	EXPECT_FALSE(ComputeSpeedsFromWire(neutral, back)) << "all told back at neutral";

	SnapPhaseValues mins;
	memset(&mins, 0, sizeof(mins));
	mins.set = 1u << PHASE_Spawn | 1u << PHASE_Death;
	mins.v[PHASE_Spawn] = 3 * kOne;
	mins.v[PHASE_Death] = -7;
	ASSERT_TRUE(ComputeMinTicsFromWire(mins, back));
	EXPECT_EQ(3 * kOne, back[PHASE_Spawn]);
	EXPECT_EQ(kNoOwnMinTics, back[PHASE_Death]) << "a negative one is none";
	EXPECT_EQ(kNoOwnMinTics, back[PHASE_See]);
	mins.set = 1u << PHASE_Death;
	EXPECT_FALSE(ComputeMinTicsFromWire(mins, back));
}

// [Doruk-Aksoy] A held weapon's entry names the blocks it has, and the set takes entries while the cap and room allow, then says it holds more.
TEST(SnapshotSubTicWire, HeldWeaponsFillTheSetUntilTheCapOrTheRoomThenSayMore)
{
	int32_t speeds[PHASE_Count], mins[PHASE_Count];
	for (int p = 0; p < PHASE_Count; p++)
	{
		speeds[p] = kOne;
		mins[p] = kNoOwnMinTics;
	}
	speeds[PHASE_Fire] = kOne / 2;
	mins[PHASE_Hold] = kOne;
	const SnapWeaponTiming both = ComputeWeaponTimingOf(0x0123, speeds, mins);
	EXPECT_EQ(0x0123, both.classId);
	EXPECT_EQ(SNAP_PROPS4_SPEEDS | SNAP_PROPS4_MINTICS, both.which);
	EXPECT_EQ(3u + 8u + 8u, ComputeWeaponTimingBytes(both));
	const SnapWeaponTiming sped = ComputeWeaponTimingOf(0x0456, speeds, nullptr);
	EXPECT_EQ(SNAP_PROPS4_SPEEDS, sped.which);
	EXPECT_EQ(11u, ComputeWeaponTimingBytes(sped));
	EXPECT_EQ(SNAP_PROPS4_MINTICS, ComputeWeaponTimingOf(1, nullptr, mins).which);
	EXPECT_EQ(11u, ComputeWeaponTimingBytes(ComputeWeaponTimingOf(1, nullptr, mins)));
	EXPECT_EQ(0, ComputeWeaponTimingOf(1, nullptr, nullptr).which);

	SnapTiming t;
	memset(&t, 0, sizeof(t));
	EXPECT_EQ(0, ComputeTimingFlags(t));
	unsigned int room = 19 + 11;
	EXPECT_TRUE(ComputeAddHeldWeapon(t, both, room));
	EXPECT_EQ(11u, room);
	EXPECT_FALSE(ComputeAddHeldWeapon(t, both, room)) << "past the room";
	EXPECT_TRUE(t.more);
	EXPECT_TRUE(ComputeAddHeldWeapon(t, sped, room)) << "a smaller one still fits";
	EXPECT_EQ(0u, room);
	EXPECT_EQ(2, t.weaponCount);
	EXPECT_EQ(0, ComputeToldWeapon(t, 0x0123));
	EXPECT_EQ(1, ComputeToldWeapon(t, 0x0456));
	EXPECT_EQ(-1, ComputeToldWeapon(t, 0x0789));
	EXPECT_EQ(SNAP_PROPS4_WEAPONS, ComputeTimingFlags(t));

	SnapTiming full;
	memset(&full, 0, sizeof(full));
	room = 100000;
	for (int w = 0; w < SNAP_PROPS_WEAPONS_MAX; w++)
		EXPECT_TRUE(ComputeAddHeldWeapon(full, sped, room));
	EXPECT_FALSE(full.more);
	EXPECT_FALSE(ComputeAddHeldWeapon(full, sped, room)) << "past the cap";
	EXPECT_TRUE(full.more);
	EXPECT_EQ(SNAP_PROPS_WEAPONS_MAX, full.weaponCount);
	full.weaponCount = 200;
	EXPECT_EQ(-1, ComputeToldWeapon(full, 0x9999)) << "a count past the cap reads no further than the list";

	SnapTiming own;
	memset(&own, 0, sizeof(own));
	own.speeds = ComputePhaseValuesOf(speeds, kOne);
	EXPECT_EQ(SNAP_PROPS4_SPEEDS, ComputeTimingFlags(own));
	own.minTics = ComputePhaseValuesOf(mins, kNoOwnMinTics);
	EXPECT_EQ(SNAP_PROPS4_SPEEDS | SNAP_PROPS4_MINTICS, ComputeTimingFlags(own));
	own.more = true;
	EXPECT_EQ(SNAP_PROPS4_TIMING, ComputeTimingFlags(own)) << "more held than told says weapons";
}

// [Doruk-Aksoy] A block marks the set phases a frame set, and a told one hands those marks on with its values.
TEST(SnapshotSubTicWire, ABlockMarksTheFrameSetPhasesAndHandsThemOn)
{
	int32_t speeds[PHASE_Count];
	for (int p = 0; p < PHASE_Count; p++)
		speeds[p] = kOne;
	speeds[PHASE_Fire] = kOne * 2;
	speeds[PHASE_Ready] = kOne / 2;
	const uint32_t frameSet = (1u << PHASE_Fire) | (1u << PHASE_See);
	const SnapPhaseValues v = ComputePhaseValuesOf(speeds, kOne, frameSet);
	EXPECT_EQ(1u << PHASE_Fire, v.frame) << "a frame mark of a neutral phase is dropped";
	EXPECT_EQ(0u, ComputePhaseValuesOf(speeds, kOne).frame);

	int32_t out[PHASE_Count] = {};
	SnapPhaseValues told = v;
	told.frame |= 0x80000000u;
	const TimingTold block = ComputeToldBlock(told, out);
	EXPECT_EQ(out, block.values);
	EXPECT_EQ(v.set, block.set);
	EXPECT_EQ(1u << PHASE_Fire, block.frame) << "only set phases in range";

	int32_t mins[PHASE_Count];
	for (int p = 0; p < PHASE_Count; p++)
		mins[p] = kNoOwnMinTics;
	mins[PHASE_Hold] = kOne;
	const SnapWeaponTiming w = ComputeWeaponTimingOf(0x0042, speeds, mins, 1u << PHASE_Ready, 1u << PHASE_Hold);
	EXPECT_EQ(1u << PHASE_Ready, w.speeds.frame);
	EXPECT_EQ(1u << PHASE_Hold, w.minTics.frame);
	EXPECT_EQ(3u + 16u + 12u, ComputeWeaponTimingBytes(w)) << "each block four bytes more for its frame mask";
	EXPECT_EQ(3u + 12u + 8u, ComputeWeaponTimingBytes(ComputeWeaponTimingOf(0x0042, speeds, mins)));
}

// [Doruk-Aksoy] The held weapons go ready first, then pending, then the rest in their order, each once.
TEST(SnapshotSubTicWire, TheHeldWeaponsGoReadyThenPendingThenTheRest)
{
	int order[5];
	ComputeHeldWeaponOrder(5, 3, 1, order);
	const int both[5] = { 3, 1, 0, 2, 4 };
	EXPECT_EQ(0, memcmp(both, order, sizeof(order)));
	ComputeHeldWeaponOrder(5, 2, 2, order);
	const int same[5] = { 2, 0, 1, 3, 4 };
	EXPECT_EQ(0, memcmp(same, order, sizeof(order))) << "a ready weapon also pending goes once";
	ComputeHeldWeaponOrder(5, -1, 4, order);
	const int pendingOnly[5] = { 4, 0, 1, 2, 3 };
	EXPECT_EQ(0, memcmp(pendingOnly, order, sizeof(order)));
	ComputeHeldWeaponOrder(3, 7, -1, order);
	const int neither[3] = { 0, 1, 2 };
	EXPECT_EQ(0, memcmp(neither, order, sizeof(neither))) << "a ready index past the count is none";
	ComputeHeldWeaponOrder(3, -1, 9, order);
	EXPECT_EQ(0, memcmp(neither, order, sizeof(neither)));
}
