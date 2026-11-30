// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] Tests for the name memo: a name's pointer finds what was stored for it until the generation moves on.
#include "gtest/gtest.h"
#include "features/name-memo/computation/namememo_compute.h"

#include <cstdint>
#include <thread>

namespace
{
int g_cvarA, g_cvarB;
const char kNameA[] = "cd_effectsthrottle";
const char kNameB[] = "isusingzandronum";

// [Doruk-Aksoy] Holders each test's own thread keeps its memos in, outliving the thread so the test can see them emptied.
ZxNameMemo *g_firstHolder = nullptr;
ZxNameMemo *g_earlyHolder = nullptr;
ZxNameMemo *g_lateHolder = nullptr;

// [Doruk-Aksoy] A thread's memo is made empty on its first use, the same one comes back after, and the thread's end frees it.
TEST(ComputeNameMemo, MadeOnFirstUseKeptThenFreedWithTheThread)
{
	bool empty = true, same = false, found = false;
	std::thread([&]
	{
		ZxNameMemo &first = ComputeNameMemoFor(g_firstHolder);
		empty = first.generation == 0u;
		for (int i = 0; i < kZxNameMemoSlots; i++)
			if (first.key[i] != nullptr || first.value[i] != nullptr) empty = false;
		ComputeNameMemoStore(first, kNameA, &g_cvarA, 1);
		ZxNameMemo &again = ComputeNameMemoFor(g_firstHolder);
		same = &again == &first;
		found = ComputeNameMemoFind(again, kNameA, 1) == &g_cvarA;
	}).join();
	EXPECT_TRUE(empty);
	EXPECT_TRUE(same);
	EXPECT_TRUE(found);
	EXPECT_EQ(g_firstHolder, nullptr);
}

// [Doruk-Aksoy] A lookup after the thread's memos were freed, as a -host +quit made from the exit handlers, gets a new memo rather than the freed one.
TEST(ComputeNameMemo, ALookupAfterTheThreadsMemosWereFreedGetsANewOne)
{
	bool earlyEmptied = false, lateMade = false, lateSame = false;
	ZxNameMemo *kept = nullptr;
	std::thread([&]
	{
		ComputeNameMemoStore(ComputeNameMemoFor(g_earlyHolder), kNameB, &g_cvarB, 1);
		// [Doruk-Aksoy] As exit() ends the calling thread's thread_locals before its handlers run.
		ComputeNameMemoReleaseThread();
		earlyEmptied = g_earlyHolder == nullptr;
		ZxNameMemo &late = ComputeNameMemoFor(g_lateHolder);
		ComputeNameMemoStore(late, kNameA, &g_cvarA, 1);
		lateMade = g_lateHolder == &late;
		lateSame = &ComputeNameMemoFor(g_lateHolder) == &late && ComputeNameMemoFind(late, kNameA, 1) == &g_cvarA;
	}).join();
	EXPECT_TRUE(earlyEmptied);
	EXPECT_TRUE(lateMade);
	EXPECT_TRUE(lateSame);
	// [Doruk-Aksoy] The thread's end left the late memo alone, as the process's end would take it; the test frees it so the leak checker stays quiet.
	kept = g_lateHolder;
	EXPECT_NE(kept, nullptr);
	delete kept;
	g_lateHolder = nullptr;
	EXPECT_EQ(g_earlyHolder, nullptr);
}

// [Doruk-Aksoy] A stored pointer is found, another pointer is not, and an empty memo finds nothing.
TEST(ComputeNameMemo, FindsWhatWasStored)
{
	ZxNameMemo memo;
	EXPECT_EQ(ComputeNameMemoFind(memo, kNameA, 1), nullptr);
	ComputeNameMemoStore(memo, kNameA, &g_cvarA, 1);
	ComputeNameMemoStore(memo, kNameB, &g_cvarB, 1);
	EXPECT_EQ(ComputeNameMemoFind(memo, kNameA, 1), &g_cvarA);
	EXPECT_EQ(ComputeNameMemoFind(memo, kNameB, 1), &g_cvarB);
	EXPECT_EQ(ComputeNameMemoFind(memo, kNameA + 1, 1), nullptr);
}

// [Doruk-Aksoy] A new generation finds nothing stored under the old one, and storing under it forgets the rest.
TEST(ComputeNameMemo, ANewGenerationForgets)
{
	ZxNameMemo memo;
	ComputeNameMemoStore(memo, kNameA, &g_cvarA, 1);
	ComputeNameMemoStore(memo, kNameB, &g_cvarB, 1);
	EXPECT_EQ(ComputeNameMemoFind(memo, kNameA, 2), nullptr);
	ComputeNameMemoStore(memo, kNameA, &g_cvarB, 2);
	EXPECT_EQ(ComputeNameMemoFind(memo, kNameA, 2), &g_cvarB);
	EXPECT_EQ(ComputeNameMemoFind(memo, kNameB, 2), nullptr);
}

// [Doruk-Aksoy] Two names in one slot keep the newer, and every slot is within the memo.
TEST(ComputeNameMemo, OneSlotKeepsTheNewer)
{
	ZxNameMemo memo;
	const char *names = "abcdefghijklmnopqrstuvwxyz0123456789";
	for (int i = 0; i < 36; i++)
	{
		EXPECT_GE(ComputeNameMemoSlot(names + i), 0);
		EXPECT_LT(ComputeNameMemoSlot(names + i), kZxNameMemoSlots);
	}
	const char *first = names, *clash = nullptr;
	for (int i = 1; i < kZxNameMemoSlots * 64 && clash == nullptr; i++)
	{
		const char *other = reinterpret_cast<const char *>(reinterpret_cast<uintptr_t>(first) + i * 8);
		if (ComputeNameMemoSlot(other) == ComputeNameMemoSlot(first)) clash = other;
	}
	ASSERT_NE(clash, nullptr);
	ComputeNameMemoStore(memo, first, &g_cvarA, 1);
	ComputeNameMemoStore(memo, clash, &g_cvarB, 1);
	EXPECT_EQ(ComputeNameMemoFind(memo, clash, 1), &g_cvarB);
	EXPECT_EQ(ComputeNameMemoFind(memo, first, 1), nullptr);
}
}
