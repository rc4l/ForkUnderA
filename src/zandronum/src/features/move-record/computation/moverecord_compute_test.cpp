// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/move-record/computation/moverecord_compute.h"

#include <gtest/gtest.h>
#include <cstdint>

using namespace zx::moverecord;
using namespace zx::netsnapshot;

namespace {

const uint64_t kGhost = 0x00000400;	// [Doruk-Aksoy] Any bit outside the bookkeeping set stands in for a flag.
const uint64_t kNoPain = 0x00000800;

MoveLog Empty()
{
	MoveLog log;
	log.count = 0;
	return log;
}

struct FakeState
{
	const FakeState *next;
};

const FakeState *NextOf(const FakeState *s)
{
	return s->next;
}

} // namespace

TEST(MoveRecordAcs, TheNumbersNeverMove)
{
	EXPECT_EQ(kGetActorMove, 24142);
	EXPECT_EQ(kGetActorMoveTic, 24143);
	EXPECT_EQ(kInterruptActorMove, 24144);
	EXPECT_EQ(kMoveMelee, 1);
	EXPECT_EQ(kMoveMissile, 2);
}

TEST(MoveRecordFields, FlagWordsGoBitByBitAndTheRestWhole)
{
	EXPECT_FALSE(ComputeFieldIsWhole(SNAPFW_FLAGS));
	EXPECT_FALSE(ComputeFieldIsWhole(SNAPFW_RENDERFLAGS2));
	EXPECT_TRUE(ComputeFieldIsWhole(kFieldAlpha));
	EXPECT_TRUE(ComputeFieldIsWhole(kFieldRenderStyle));
	EXPECT_TRUE(ComputeFieldIsWhole(kFieldGravity));
	EXPECT_FALSE(ComputeFieldIsWhole(kFieldCount));
}

// [Doruk-Aksoy] Reading in the snapshot's word order and writing by FlagSet, a word added to one and not the other shows here.
TEST(MoveRecordFields, EachSnapshotWordWritesBackThroughItsOwnFlagSet)
{
	bool used[kSetCount] = {};
	for (int field = 0; field < SNAPFW_COUNT; ++field)
	{
		const int set = ComputeFlagWordSet(field);
		ASSERT_GT(set, kSetUnknown) << "snapshot word " << field << " has no FlagSet";
		ASSERT_LT(set, kSetCount) << "snapshot word " << field;
		EXPECT_FALSE(used[set]) << "FlagSet " << set << " twice";
		used[set] = true;
	}
	// [Doruk-Aksoy] Every FlagSet but STFlags, which the snapshot does not carry, has a word.
	for (int set = kSetFlags; set < kSetCount; ++set)
		EXPECT_EQ(used[set], set != kSetFlagsST) << "FlagSet " << set;
	EXPECT_EQ(ComputeFlagWordSet(SNAPFW_FLAGS), kSetFlags);
	EXPECT_EQ(ComputeFlagWordSet(SNAPFW_FLAGS8), kSetFlags8);
	EXPECT_EQ(ComputeFlagWordSet(SNAPFW_MVFLAGS), kSetMvFlags);
	EXPECT_EQ(ComputeFlagWordSet(SNAPFW_RENDERFLAGS2), kSetRenderFlags2);
	EXPECT_EQ(ComputeFlagWordSet(kFieldAlpha), kSetUnknown);
	EXPECT_EQ(ComputeFlagWordSet(-1), kSetUnknown);
}

TEST(MoveRecordFields, BookkeepingBitsAreNeverLogged)
{
	const uint64_t flags = ComputeFieldLoggable(SNAPFW_FLAGS);
	EXPECT_EQ(flags & (kMF_JUSTHIT | kMF_JUSTATTACKED | kMF_INCHASE | kMF_INFLOAT), 0u);
	EXPECT_NE(flags & kGhost, 0u);
	EXPECT_EQ(ComputeFieldLoggable(SNAPFW_FLAGS4) & kMF4_INCOMBAT, 0u);
	EXPECT_EQ(ComputeFieldLoggable(SNAPFW_FUAFLAGS) & kFUAF_HELD, 0u);
	EXPECT_EQ(ComputeFieldLoggable(SNAPFW_FLAGS2) & zx::netsnapshot::ComputeFlagInternal(SNAPFW_FLAGS2), 0u);
	EXPECT_EQ(ComputeFieldLoggable(SNAPFW_FLAGS3), 0xFFFFFFFFull);
	EXPECT_EQ(ComputeFieldLoggable(kFieldAlpha), ~0ull);
	EXPECT_EQ(ComputeFieldLoggable(-1), 0u);
}

TEST(MoveRecordLog, AChangeKeepsWhatWasThereFirst)
{
	MoveLog log = Empty();
	EXPECT_TRUE(ComputeNoteChange(log, SNAPFW_FLAGS3, 0, kGhost));
	ASSERT_EQ(log.count, 1);
	EXPECT_EQ(log.entries[0].field, SNAPFW_FLAGS3);
	EXPECT_EQ(log.entries[0].mask, kGhost);
	EXPECT_EQ(log.entries[0].original, 0u);
	EXPECT_EQ(log.entries[0].left, kGhost);
	// [Doruk-Aksoy] A second bit of the same word joins the entry, the first keeping its original.
	EXPECT_TRUE(ComputeNoteChange(log, SNAPFW_FLAGS3, kGhost, kGhost | kNoPain));
	ASSERT_EQ(log.count, 1);
	EXPECT_EQ(log.entries[0].mask, kGhost | kNoPain);
	EXPECT_EQ(log.entries[0].original, 0u);
	EXPECT_EQ(log.entries[0].left, kGhost | kNoPain);
}

TEST(MoveRecordLog, NoChangeAndBookkeepingLeaveNothing)
{
	MoveLog log = Empty();
	EXPECT_FALSE(ComputeNoteChange(log, SNAPFW_FLAGS, 5, 5));
	EXPECT_FALSE(ComputeNoteChange(log, SNAPFW_FLAGS, 0, kMF_JUSTATTACKED | kMF_INCHASE));
	EXPECT_FALSE(ComputeNoteChange(log, kFieldGravity, 65536, 65536));
	EXPECT_EQ(log.count, 0);
}

TEST(MoveRecordLog, PuttingABitBackDropsItAndAnEmptyEntryGoes)
{
	MoveLog log = Empty();
	ComputeNoteChange(log, SNAPFW_FLAGS3, 0, kGhost | kNoPain);
	ComputeNoteChange(log, SNAPFW_FLAGS3, kGhost | kNoPain, kNoPain);
	ASSERT_EQ(log.count, 1);
	EXPECT_EQ(log.entries[0].mask, kNoPain);
	ComputeNoteChange(log, SNAPFW_FLAGS3, kNoPain, 0);
	EXPECT_EQ(log.count, 0);
}

TEST(MoveRecordLog, AWholeValueKeepsItsFirstAndGoesWhenBack)
{
	MoveLog log = Empty();
	ComputeNoteChange(log, kFieldAlpha, 65536, 32768);
	ComputeNoteChange(log, kFieldAlpha, 32768, 16384);
	ASSERT_EQ(log.count, 1);
	EXPECT_EQ(log.entries[0].original, 65536u);
	EXPECT_EQ(log.entries[0].left, 16384u);
	// [Doruk-Aksoy] A value sharing some bits with the original is still a change, not part of one.
	ComputeNoteChange(log, kFieldAlpha, 16384, 65536 | 1);
	ASSERT_EQ(log.count, 1);
	ComputeNoteChange(log, kFieldAlpha, 65536 | 1, 65536);
	EXPECT_EQ(log.count, 0);
}

TEST(MoveRecordLog, EntriesForOtherFieldsStayWhenOneGoes)
{
	MoveLog log = Empty();
	ComputeNoteChange(log, SNAPFW_FLAGS3, 0, kGhost);
	ComputeNoteChange(log, kFieldAlpha, 65536, 32768);
	ComputeNoteChange(log, kFieldGravity, 65536, 0);
	ComputeNoteChange(log, SNAPFW_FLAGS3, kGhost, 0);
	ASSERT_EQ(log.count, 2);
	EXPECT_EQ(log.entries[0].field, kFieldGravity);
	EXPECT_EQ(log.entries[1].field, kFieldAlpha);
}

TEST(MoveRecordRestore, BitsAtWhatTheMoveLeftGoBack)
{
	MoveLog log = Empty();
	ComputeNoteChange(log, SNAPFW_FLAGS3, kNoPain, kGhost);
	const MoveLogEntry &e = log.entries[0];
	EXPECT_EQ(ComputeRestoredValue(e, kGhost), kNoPain);
	// [Doruk-Aksoy] A bit something else changed after the move stays as that left it.
	EXPECT_EQ(ComputeRestoredValue(e, kGhost | kNoPain), kNoPain);
	// [Doruk-Aksoy] GHOST cleared since by something else stays off, while NOPAIN, still as the move left it, comes back.
	EXPECT_EQ(ComputeRestoredValue(e, 0), kNoPain);
	// [Doruk-Aksoy] Bits outside the entry are never touched.
	EXPECT_EQ(ComputeRestoredValue(e, kGhost | 1), kNoPain | 1);
}

TEST(MoveRecordRestore, AWholeValueGoesBackOnlyIfUntouchedSince)
{
	MoveLog log = Empty();
	ComputeNoteChange(log, kFieldAlpha, 65536, 32768);
	EXPECT_EQ(ComputeRestoredValue(log.entries[0], 32768), 65536u);
	EXPECT_EQ(ComputeRestoredValue(log.entries[0], 8192), 8192u);
}

TEST(MoveRecordSpans, InsideIsFromTheFirstStateToBeforeTheLength)
{
	EXPECT_TRUE(ComputeInSpan(0, 8));
	EXPECT_TRUE(ComputeInSpan(7, 8));
	EXPECT_FALSE(ComputeInSpan(8, 8));
	EXPECT_FALSE(ComputeInSpan(-1, 8));
	EXPECT_FALSE(ComputeInSpan(0, 0));
}

TEST(MoveRecordSpans, ASequenceRunsWhileEachNextIsTheStateAfter)
{
	FakeState s[5];
	s[0].next = &s[1];
	s[1].next = &s[2];
	s[2].next = &s[0];	// [Doruk-Aksoy] Loop back to the first.
	s[3].next = &s[4];
	s[4].next = NULL;
	EXPECT_EQ(ComputeRunLength(&s[0], NextOf, 64), 3);
	EXPECT_EQ(ComputeRunLength(&s[3], NextOf, 64), 2);
	EXPECT_EQ(ComputeRunLength(&s[0], NextOf, 2), 2);
	EXPECT_EQ(ComputeRunLength(&s[0], NextOf, 0), 0);
	EXPECT_EQ(ComputeRunLength<FakeState>(NULL, NextOf, 64), 0);
}
