// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

#include "flags_compute.h"
#include <gtest/gtest.h>
#include <string.h>

using namespace zx::netsnapshot;

// [Kaori-Chani] The module's own bits and MF_FRIENDLY, which misc carries, never ride FLAGS.
TEST(SnapshotFlags, TheCarriedMaskLeavesOutTheModulesBitsAndFriendly)
{
	const uint32_t flags = ComputeFlagCarried(SNAPFW_FLAGS);
	EXPECT_EQ(0u, flags & (SNAP_MF_NOBLOCKMAP | SNAP_MF_NOGRAVITY | SNAP_MF_NOCLIP));
	EXPECT_EQ(0u, flags & (SNAP_MF_SHOOTABLE | SNAP_MF_SOLID));
	EXPECT_EQ(0u, flags & SNAP_MF_FRIENDLY);
	EXPECT_EQ(0u, ComputeFlagCarried(SNAPFW_FLAGS5) & SNAP_MF5_NOINTERACTION);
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
		EXPECT_EQ(0u, ComputeFlagCarried(k) & ComputeFlagInternal(k)) << ComputeFlagWordName(k);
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
	ComputeFlagCapture(actor, cls, out);
	EXPECT_EQ(0u, out.w[SNAPFW_FLAGS]);
	EXPECT_EQ(0x00000400u, out.w[SNAPFW_FLAGS4]);
	EXPECT_EQ(0x1u, out.w[SNAPFW_RENDERFLAGS2]);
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
}

// [Kaori-Chani] A stop reads a carried bit as the mirror holds it, a script's change included, and
// a forced or internal bit as the class has it, so every mirror doesn't read as non-interacting.
TEST(SnapshotFlags, AStopReadsTheMirrorsCarriedBitsAndTheClasssForcedOnes)
{
	const uint32_t missile = 0x00010000u, rip = 0x00000400u;
	EXPECT_EQ(0u, ComputeStopWord(SNAPFW_FLAGS, SNAP_MF_NOCLIP | SNAP_MF_NOBLOCKMAP, missile)
		& (missile | SNAP_MF_NOCLIP | SNAP_MF_NOBLOCKMAP)) << "missile cleared, forced bits not";
	EXPECT_EQ(missile | SNAP_MF_SOLID, ComputeStopWord(SNAPFW_FLAGS, missile | SNAP_MF_NOCLIP,
		SNAP_MF_SOLID)) << "the mirror's missile bit, the class's solid one";
	EXPECT_EQ(0u, ComputeStopWord(SNAPFW_FLAGS5, SNAP_MF5_NOINTERACTION, 0));
	EXPECT_EQ(rip, ComputeStopWord(SNAPFW_FLAGS2, rip, 0)) << "a ripper given by script";
	EXPECT_EQ(SNAP_MF6_INTRYMOVE, ComputeStopWord(SNAPFW_FLAGS6, 0, SNAP_MF6_INTRYMOVE));
	EXPECT_EQ(0x5u, ComputeStopWord(SNAPFW_BOUNCEFLAGS, 0x5u, 0x7u)) << "a bounce cleared";
	EXPECT_EQ(0x3u, ComputeStopWord(-1, 0xCu, 0x3u)) << "no such word: the class's";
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

// [Kaori-Chani] The report's tally counts each bit that changed, and its top list ranks them.
TEST(SnapshotFlags, TheReportCountsEachChangedBitAndRanksThem)
{
	static uint64_t counts[SNAP_FLAGWORDS][32];
	memset(counts, 0, sizeof(counts));
	SnapFlagWords a, b;
	memset(&a, 0, sizeof(a));
	memset(&b, 0, sizeof(b));
	b.w[SNAPFW_FLAGS] = 0x00400000u | 0x80000000u;
	b.w[SNAPFW_FLAGS4] = 0x00000400u;
	ComputeFlagBitTally(a, b, counts);
	ComputeFlagBitTally(b, a, counts);
	a.w[SNAPFW_FLAGS4] = 0x00000400u;
	ComputeFlagBitTally(b, a, counts);
	EXPECT_EQ(3u, counts[SNAPFW_FLAGS][22]);
	EXPECT_EQ(3u, counts[SNAPFW_FLAGS][31]);
	EXPECT_EQ(2u, counts[SNAPFW_FLAGS4][10]);

	SnapFlagBitCount top[2];
	ASSERT_EQ(2u, ComputeFlagBitTop(counts, top, 2));
	EXPECT_EQ(SNAPFW_FLAGS, top[0].word);
	EXPECT_EQ(0x00400000u, top[0].bit) << "equals in bit order";
	EXPECT_EQ(0x80000000u, top[1].bit);
	SnapFlagBitCount all[8];
	ASSERT_EQ(3u, ComputeFlagBitTop(counts, all, 8));
	EXPECT_EQ(SNAPFW_FLAGS4, all[2].word);
	EXPECT_EQ(2u, all[2].recs);
	counts[SNAPFW_RENDERFLAGS][0] = 5;
	ASSERT_EQ(2u, ComputeFlagBitTop(counts, top, 2));
	EXPECT_EQ(SNAPFW_RENDERFLAGS, top[0].word) << "a later, larger count moves ahead";
	EXPECT_EQ(0x00400000u, top[1].bit);
	ASSERT_EQ(4u, ComputeFlagBitTop(counts, all, 8));
	EXPECT_EQ(5u, all[0].recs);
	EXPECT_EQ(SNAPFW_FLAGS4, all[3].word);
	EXPECT_STREQ("renderflags2", ComputeFlagWordName(SNAPFW_RENDERFLAGS2));
	EXPECT_STREQ("?", ComputeFlagWordName(-1));
}

// [Kaori-Chani] The census's seven bits are ComputeFlagForced's, one index a bit, and nothing else.
TEST(SnapshotFlags, TheCensusPacksExactlyTheForcedBits)
{
	uint32_t words[SNAP_FLAGWORDS];
	for (int k = 0; k < SNAP_FLAGWORDS; ++k)
		words[k] = ComputeFlagForced(k);
	EXPECT_EQ((1u << SNAP_FORCED_BITS) - 1, ComputeForcedPack(words));
	for (int k = 0; k < SNAP_FLAGWORDS; ++k)
		words[k] = ~ComputeFlagForced(k);
	EXPECT_EQ(0u, ComputeForcedPack(words)) << "no other bit packs";
	memset(words, 0, sizeof(words));
	words[SNAPFW_FLAGS] = SNAP_MF_SOLID;
	words[SNAPFW_RENDERFLAGS] = SNAP_RF_INVISIBLE;
	EXPECT_EQ((1u << 0) | (1u << 6), ComputeForcedPack(words));
	EXPECT_STREQ("SOLID", ComputeForcedBitName(0));
	EXPECT_STREQ("SHOOTABLE", ComputeForcedBitName(1));
	EXPECT_STREQ("NOINTERACTION", ComputeForcedBitName(5));
	EXPECT_STREQ("INVISIBLE", ComputeForcedBitName(6));
	EXPECT_STREQ("?", ComputeForcedBitName(-1));
	EXPECT_STREQ("?", ComputeForcedBitName(SNAP_FORCED_BITS));
}

// [Kaori-Chani] A change counts unless the corpse rule makes it on the mirror: SOLID and SHOOTABLE
// cleared on a corpse, at its death or tics later, and set back by a raise.
TEST(SnapshotFlags, TheCensusLeavesOutWhatTheCorpseRuleGets)
{
	const uint32_t solid = 1u << 0, shootable = 1u << 1, nogravity = 1u << 3;
	const uint32_t life = solid | shootable;
	EXPECT_EQ(0u, ComputeForcedChanged(life, life, false, false));
	EXPECT_EQ(solid, ComputeForcedChanged(life, shootable, false, false)) << "a script's clear";
	EXPECT_EQ(nogravity, ComputeForcedChanged(life, life | nogravity, false, false));
	EXPECT_EQ(0u, ComputeForcedChanged(life, solid, false, true)) << "the death's SHOOTABLE";
	EXPECT_EQ(0u, ComputeForcedChanged(solid, 0, true, true)) << "A_Unblock's SOLID, tics later";
	EXPECT_EQ(nogravity, ComputeForcedChanged(solid, nogravity, true, true))
		<< "another bit on a corpse still counts";
	EXPECT_EQ(solid, ComputeForcedChanged(0, solid, true, true)) << "a corpse made solid counts";
	EXPECT_EQ(0u, ComputeForcedChanged(0, life, true, false)) << "the raise's restore";
	EXPECT_EQ(life, ComputeForcedChanged(life, 0, true, false))
		<< "a clear as the corpse bit clears counts";
}

// [Kaori-Chani] Each changed bit counts against its class, past the table's classes as others, and
// the top lists a bit's classes most first, first seen first between equals.
TEST(SnapshotFlags, TheCensusTalliesByBitAndClass)
{
	static SnapForcedTally t;
	memset(&t, 0, sizeof(t));
	ComputeForcedTally((1u << 0) | (1u << 3), 100, t);
	ComputeForcedTally(1u << 0, 200, t);
	ComputeForcedTally(1u << 0, 200, t);
	ComputeForcedTally(1u << 0, 300, t);
	ComputeForcedTally(0, 400, t);
	EXPECT_EQ(4u, t.changes[0]);
	EXPECT_EQ(1u, t.changes[3]);
	EXPECT_EQ(0u, t.changes[1]);
	EXPECT_EQ(3u, t.nClasses[0]);

	SnapForcedClassCount top[2];
	ASSERT_EQ(2u, ComputeForcedTop(t, 0, top, 2));
	EXPECT_EQ(200u, top[0].classId);
	EXPECT_EQ(2u, top[0].changes);
	EXPECT_EQ(100u, top[1].classId) << "first seen first between equals";
	ASSERT_EQ(1u, ComputeForcedTop(t, 0, top, 1));
	EXPECT_EQ(200u, top[0].classId) << "a later class counted more displaces a full list's";
	EXPECT_EQ(1u, ComputeForcedTop(t, 3, top, 2));
	EXPECT_EQ(0u, ComputeForcedTop(t, 1, top, 2));
	EXPECT_EQ(0u, ComputeForcedTop(t, -1, top, 2));
	EXPECT_EQ(0u, ComputeForcedTop(t, SNAP_FORCED_BITS, top, 2));

	for (uint32_t c = 1000; c < 1000 + SNAP_FORCED_CLASSES; ++c)
		ComputeForcedTally(1u << 6, c, t);
	ComputeForcedTally(1u << 6, 5000, t);
	ComputeForcedTally(1u << 6, 1000, t);
	EXPECT_EQ((unsigned int)SNAP_FORCED_CLASSES, t.nClasses[6]);
	EXPECT_EQ(1u, t.others[6]) << "a class past the table";
	EXPECT_EQ(SNAP_FORCED_CLASSES + 2u, t.changes[6]);
	ASSERT_EQ(1u, ComputeForcedTop(t, 6, top, 1));
	EXPECT_EQ(1000u, top[0].classId);
	EXPECT_EQ(2u, top[0].changes);
}
