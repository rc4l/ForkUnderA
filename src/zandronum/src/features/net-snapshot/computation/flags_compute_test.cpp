// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

#include "flags_compute.h"
#include <gtest/gtest.h>
#include <string.h>

using namespace zx::netsnapshot;

// [Kaori-Chani] The module's own bits but NOINTERACTION, and MF_FRIENDLY, which misc carries, never
// ride FLAGS.
TEST(SnapshotFlags, TheCarriedMaskLeavesOutTheModulesBitsAndFriendly)
{
	const uint32_t flags = ComputeFlagCarried(SNAPFW_FLAGS);
	EXPECT_EQ(0u, flags & (SNAP_MF_NOBLOCKMAP | SNAP_MF_NOGRAVITY | SNAP_MF_NOCLIP));
	EXPECT_EQ(0u, flags & (SNAP_MF_SHOOTABLE | SNAP_MF_SOLID));
	EXPECT_EQ(0u, flags & SNAP_MF_FRIENDLY);
	EXPECT_EQ(SNAP_MF5_NOINTERACTION, ComputeFlagCarried(SNAPFW_FLAGS5) & SNAP_MF5_NOINTERACTION)
		<< "forced on a mirror, but carried for the server's stops and smoke";
	EXPECT_EQ(SNAP_MF5_NOINTERACTION, ComputeFlagForced(SNAPFW_FLAGS5));
	EXPECT_EQ(0u, ComputeFlagCarried(SNAPFW_RENDERFLAGS) & SNAP_RF_INVISIBLE);
	EXPECT_EQ(0xFFFFFFFFu, ComputeFlagCarried(SNAPFW_FLAGS3)) << "a word with no rule carries all";
	EXPECT_EQ(0u, ComputeFlagCarried(SNAPFW_COUNT)) << "past the words carries nothing";
}

// [Kaori-Chani] The internal list, one place to edit: each bit checked against the script paths.
TEST(SnapshotFlags, TheInternalListIsLeftOutOfItsWords)
{
	EXPECT_EQ(SNAP_MF_INCHASE, ComputeFlagInternal(SNAPFW_FLAGS));
	EXPECT_EQ(SNAP_MF2_ONMOBJ, ComputeFlagInternal(SNAPFW_FLAGS2));
	EXPECT_EQ(SNAP_MF4_SCROLLMOVE | SNAP_MF4_VFRICTION, ComputeFlagInternal(SNAPFW_FLAGS4));
	EXPECT_EQ(SNAP_MF5_AVOIDINGDROPOFF, ComputeFlagInternal(SNAPFW_FLAGS5));
	EXPECT_EQ(SNAP_MF6_ARMED | SNAP_MF6_INTRYMOVE, ComputeFlagInternal(SNAPFW_FLAGS6));
	EXPECT_EQ(SNAP_MF7_HANDLENODELAY, ComputeFlagInternal(SNAPFW_FLAGS7));
	EXPECT_EQ(SNAP_RF_FULLBRIGHT, ComputeFlagInternal(SNAPFW_RENDERFLAGS));
	for (int k = 0; k < SNAPFW_COUNT; ++k)
		EXPECT_EQ(0u, ComputeFlagCarried(k) & ComputeFlagInternal(k)) << "word " << k;
}

// [Kaori-Chani] A capture holds only the carried difference, so an actor at its class's words, or
// one off it only in a left-out bit, carries nothing, at an enter as later.
TEST(SnapshotFlags, ACaptureHoldsOnlyTheCarriedDifference)
{
	uint32_t cls[SNAP_FLAGWORDS], actor[SNAP_FLAGWORDS];
	for (int k = 0; k < SNAP_FLAGWORDS; ++k)
		cls[k] = actor[k] = 0x11110000u + (uint32_t)k;
	SnapFlagWords out;
	memset(&out, 0xAB, sizeof(out));
	ComputeFlagCapture(actor, cls, out);
	for (int k = 0; k < SNAP_FLAGWORDS; ++k)
		EXPECT_EQ(0u, out.w[k]);

	actor[SNAPFW_FLAGS] ^= SNAP_MF_INCHASE | SNAP_MF_FRIENDLY | SNAP_MF_NOCLIP;
	actor[SNAPFW_FLAGS4] ^= 0x00000400u;
	actor[SNAPFW_RENDERFLAGS2] ^= 0x1u;
	actor[SNAPFW_FLAGS5] ^= SNAP_MF5_NOINTERACTION;
	ComputeFlagCapture(actor, cls, out);
	EXPECT_EQ(0u, out.w[SNAPFW_FLAGS]);
	EXPECT_EQ(0x00000400u, out.w[SNAPFW_FLAGS4]);
	EXPECT_EQ(0x1u, out.w[SNAPFW_RENDERFLAGS2]);
	EXPECT_EQ(SNAP_MF5_NOINTERACTION, out.w[SNAPFW_FLAGS5]) << "a script's NOINTERACTION";
}

// [Kaori-Chani] A bright state's bit is never carried, so a projectile whose first state is bright
// enters without FLAGS, and a mirror keeps the bit its own SetState gave it.
TEST(SnapshotFlags, TheBrightBitIsTheMirrorsOwn)
{
	uint32_t cls[SNAP_FLAGWORDS], actor[SNAP_FLAGWORDS];
	for (int k = 0; k < SNAP_FLAGWORDS; ++k)
		cls[k] = actor[k] = 0;
	actor[SNAPFW_RENDERFLAGS] = SNAP_RF_FULLBRIGHT;
	SnapFlagWords out;
	ComputeFlagCapture(actor, cls, out);
	EXPECT_EQ(0u, out.w[SNAPFW_RENDERFLAGS]) << "a bright first state carries nothing";

	const uint32_t xflip = 0x00000004u;
	EXPECT_EQ(SNAP_RF_FULLBRIGHT | xflip,
		ComputeFlagApply(SNAPFW_RENDERFLAGS, SNAP_RF_FULLBRIGHT, 0, xflip)) << "kept, set";
	EXPECT_EQ(xflip, ComputeFlagApply(SNAPFW_RENDERFLAGS, 0, SNAP_RF_FULLBRIGHT,
		xflip | SNAP_RF_FULLBRIGHT)) << "kept clear, whatever the class and the wire say";
}

// [Kaori-Chani] The apply rule: the carried bits are the class's with the difference applied, and
// the forced bits and MF_FRIENDLY stay as the mirror holds them.
TEST(SnapshotFlags, AMirrorTakesTheCarriedBitsAndKeepsTheForcedAndFriendly)
{
	const uint32_t cls = SNAP_MF_SOLID | SNAP_MF_SHOOTABLE | 0x00400000u;
	const uint32_t mirror = SNAP_MF_NOBLOCKMAP | SNAP_MF_NOCLIP | SNAP_MF_FRIENDLY | 0x00400000u
		| 0x00000100u;
	const uint32_t got = ComputeFlagApply(SNAPFW_FLAGS, mirror, cls, 0x00400000u | 0x00000040u);
	EXPECT_EQ(SNAP_MF_NOBLOCKMAP | SNAP_MF_NOCLIP | SNAP_MF_FRIENDLY | 0x00000040u, got)
		<< "the forced and friendly bits kept, a dropped bit and a local one undone";
	EXPECT_EQ(0x00400000u | SNAP_MF_NOCLIP,
		ComputeFlagApply(SNAPFW_FLAGS, SNAP_MF_NOCLIP | 0x1u, 0x00400000u, 0))
		<< "no difference: the class's carried bits";
	EXPECT_EQ(SNAP_RF_INVISIBLE | 0x4u,
		ComputeFlagApply(SNAPFW_RENDERFLAGS, SNAP_RF_INVISIBLE, 0, 0x4u));
	EXPECT_EQ(SNAP_MF_INCHASE,
		ComputeFlagApply(SNAPFW_FLAGS, SNAP_MF_INCHASE, 0, 0)) << "an internal bit is the mirror's";
	EXPECT_EQ(SNAP_MF5_NOINTERACTION | 0x4u, ComputeFlagApply(SNAPFW_FLAGS5,
		SNAP_MF5_NOINTERACTION, SNAP_MF5_NOINTERACTION, SNAP_MF5_NOINTERACTION | 0x4u))
		<< "NOINTERACTION stays the mirror's, whatever the wire carries";
}

// [Kaori-Chani] The server's word is the class's with the carried difference, so a script's
// NOINTERACTION reaches it either way, and a bit the wire leaves out is the class's.
TEST(SnapshotFlags, TheServersWordIsTheClasssWithTheCarriedDifference)
{
	EXPECT_EQ(SNAP_MF5_NOINTERACTION,
		ComputeFlagServerWord(SNAPFW_FLAGS5, 0, SNAP_MF5_NOINTERACTION)) << "set by a script";
	EXPECT_EQ(0u, ComputeFlagServerWord(SNAPFW_FLAGS5, SNAP_MF5_NOINTERACTION,
		SNAP_MF5_NOINTERACTION)) << "cleared on a class that has it";
	EXPECT_EQ(SNAP_MF5_AVOIDINGDROPOFF, ComputeFlagServerWord(SNAPFW_FLAGS5,
		SNAP_MF5_AVOIDINGDROPOFF, SNAP_MF5_AVOIDINGDROPOFF)) << "an internal bit is the class's";
	EXPECT_EQ(0x3u, ComputeFlagServerWord(-1, 0x3u, 0xFu)) << "no such word: the class's";
}

// [MGOOOOOO] Seen 2026-12-26 at level 3: a dead monster still read as one that can be shot, so the crosshair's name line took its body for a living one.
TEST(SnapshotFlags, OneThatDiedCanNoLongerBeShot)
{
	EXPECT_EQ(SNAP_MF_CORPSE, ComputeFlagServerWord(SNAPFW_FLAGS, SNAP_MF_SHOOTABLE, SNAP_MF_CORPSE));
	EXPECT_EQ(SNAP_MF_SHOOTABLE, ComputeFlagServerWord(SNAPFW_FLAGS, SNAP_MF_SHOOTABLE, 0)) << "alive";
	EXPECT_EQ(SNAP_MF_SHOOTABLE | SNAP_MF_CORPSE, ComputeFlagServerWord(SNAPFW_FLAGS, SNAP_MF_SHOOTABLE | SNAP_MF_CORPSE, 0)) << "a class of corpses that can be shot";
	EXPECT_EQ(SNAP_MF_SHOOTABLE | SNAP_MF_CORPSE, ComputeFlagServerWord(SNAPFW_FLAGS2, SNAP_MF_SHOOTABLE, SNAP_MF_CORPSE)) << "another word's bits of the same values";
}

// [Kaori-Chani] A stop reads a carried bit as the mirror holds it, a script's change included, and
// a forced or internal bit as the class has it, so every mirror doesn't read as non-interacting.
TEST(SnapshotFlags, AStopReadsTheMirrorsCarriedBitsAndTheClasssForcedOnes)
{
	const uint32_t missile = 0x00010000u, rip = 0x00000400u;
	EXPECT_EQ(0u, ComputeStopWord(SNAPFW_FLAGS, SNAP_MF_NOCLIP | SNAP_MF_NOBLOCKMAP, missile,
		missile) & (missile | SNAP_MF_NOCLIP | SNAP_MF_NOBLOCKMAP))
		<< "missile cleared, forced bits not";
	EXPECT_EQ(missile | SNAP_MF_SOLID, ComputeStopWord(SNAPFW_FLAGS, missile | SNAP_MF_NOCLIP,
		SNAP_MF_SOLID, missile)) << "the mirror's missile bit, the class's solid one";
	EXPECT_EQ(0u, ComputeStopWord(SNAPFW_FLAGS5, SNAP_MF5_NOINTERACTION, 0, 0));
	EXPECT_EQ(SNAP_MF5_NOINTERACTION, ComputeStopWord(SNAPFW_FLAGS5, SNAP_MF5_NOINTERACTION, 0,
		SNAP_MF5_NOINTERACTION)) << "NOINTERACTION a server's script set";
	EXPECT_EQ(0u, ComputeStopWord(SNAPFW_FLAGS5, SNAP_MF5_NOINTERACTION, SNAP_MF5_NOINTERACTION,
		SNAP_MF5_NOINTERACTION)) << "NOINTERACTION a server's script cleared";
	EXPECT_EQ(rip, ComputeStopWord(SNAPFW_FLAGS2, rip, 0, rip)) << "a ripper given by script";
	EXPECT_EQ(0u, ComputeStopWord(SNAPFW_FLAGS2, 0, 0, rip)) << "a carried bit is the mirror's";
	EXPECT_EQ(SNAP_MF6_INTRYMOVE, ComputeStopWord(SNAPFW_FLAGS6, 0, SNAP_MF6_INTRYMOVE, 0));
	EXPECT_EQ(0x5u, ComputeStopWord(SNAPFW_BOUNCEFLAGS, 0x5u, 0x7u, 0x2u)) << "a bounce cleared";
	EXPECT_EQ(0x3u, ComputeStopWord(-1, 0xCu, 0x3u, 0xFu)) << "no such word: the class's";
}

// [MGOOOOOO] Seen 2026-12-26 at level 2: a mirror kept its class's flags, so a dead monster's body was drawn lifted out of the floor and a BRIGHT given in play never showed.
TEST(SnapshotFlags, AMirrorFollowsItsCopysBitsButTheParkedTheLinkedAndTheMissileMark)
{
	const uint32_t flags = ComputeFlagFollowed(SNAPFW_FLAGS), corpse = 0x00100000u;
	EXPECT_EQ(corpse | SNAP_MF_FRIENDLY, flags & (corpse | SNAP_MF_FRIENDLY));
	EXPECT_EQ(0u, flags & (SNAP_MF_NOBLOCKMAP | SNAP_MF_NOGRAVITY | SNAP_MF_NOCLIP | SNAP_MF_SHOOTABLE | SNAP_MF_SOLID | SNAP_MF_INCHASE));
	EXPECT_EQ(0u, flags & (SNAP_MF_NOSECTOR | SNAP_MF_MISSILE));
	EXPECT_EQ(0u, ComputeFlagFollowed(SNAPFW_FLAGS5) & (SNAP_MF5_NOINTERACTION | SNAP_MF5_AVOIDINGDROPOFF));
	EXPECT_EQ(~(SNAP_RF_INVISIBLE | SNAP_RF_FULLBRIGHT), ComputeFlagFollowed(SNAPFW_RENDERFLAGS));
	EXPECT_EQ(0xFFFFFFFFu, ComputeFlagFollowed(SNAPFW_FLAGS3)) << "a word with no rule follows whole";
	EXPECT_EQ(0u, ComputeFlagFollowed(SNAPFW_COUNT));
}

// [Kaori-Chani] The summary is zero for no words, so a state that carries none compares and sums
// as a zeroed one, and changes with a word's value or its place.
TEST(SnapshotFlags, TheSummaryIsZeroForNoneAndFollowsEachWord)
{
	SnapFlagWords fw;
	memset(&fw, 0, sizeof(fw));
	WORD mask = 0xFFFF;
	DWORD digest = 0xFFFFFFFFu;
	SummarizeFlagWords(fw, mask, digest);
	EXPECT_EQ(0, mask);
	EXPECT_EQ(0u, digest);

	fw.w[3] = 0x400;
	SummarizeFlagWords(fw, mask, digest);
	EXPECT_EQ(1 << 3, mask);
	const DWORD d1 = digest;
	fw.w[3] = 0x800;
	SummarizeFlagWords(fw, mask, digest);
	EXPECT_NE(d1, digest);
	fw.w[3] = 0;
	fw.w[4] = 0x400;
	SummarizeFlagWords(fw, mask, digest);
	EXPECT_EQ(1 << 4, mask);
	EXPECT_NE(d1, digest);
}

