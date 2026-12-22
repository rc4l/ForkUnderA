// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

#include "features/mcp-bridge/computation/simjournal_compute.h"

#include <gtest/gtest.h>

using namespace zx::mcp;

namespace {

JournalLook Look(int frame = 0)
{
	return JournalLook{ "DoomImp", "TROO", frame, 0x10002, 3, 0x8000 };
}

JournalActor Actor(uint32_t serial, JournalLook look, int x = 1, int y = 2, int z = 3)
{
	return JournalActor{ serial, look, x, y, z };
}

} // namespace

TEST(SimJournal, LooksAreTheSameOnlyWhenEveryFieldIs)
{
	const JournalLook base = Look();
	EXPECT_TRUE(ComputeSameLook(base, base));
	JournalLook l = base; l.cls = "Zombieman"; EXPECT_FALSE(ComputeSameLook(base, l));
	l = base; l.sprite = "POSS"; EXPECT_FALSE(ComputeSameLook(base, l));
	l = base; l.frame = 1; EXPECT_FALSE(ComputeSameLook(base, l));
	l = base; l.translation = 0; EXPECT_FALSE(ComputeSameLook(base, l));
	l = base; l.style = 1; EXPECT_FALSE(ComputeSameLook(base, l));
	l = base; l.alpha = 0x10000; EXPECT_FALSE(ComputeSameLook(base, l));
}

TEST(SimJournal, TheFirstTicWritesEveryActorInTheOrderGiven)
{
	JournalLooks last;
	const std::vector<std::string> lines = ComputeJournalLines(7, { Actor(5, Look()), Actor(2, Look(4), -10, 20, -30) }, last);
	ASSERT_EQ(lines.size(), 2u);
	EXPECT_EQ(lines[0], "7 J 5 DoomImp TROO A 65538 3 32768 1 2 3");
	EXPECT_EQ(lines[1], "7 J 2 DoomImp TROO E 65538 3 32768 -10 20 -30");
	EXPECT_EQ(last.size(), 2u);
}

TEST(SimJournal, AMoveAloneWritesNothingAndAChangedLookWritesItsLine)
{
	JournalLooks last;
	ComputeJournalLines(1, { Actor(1, Look()), Actor(2, Look()) }, last);
	const std::vector<std::string> lines = ComputeJournalLines(2, { Actor(1, Look(), 50, 60, 70), Actor(2, Look(1)) }, last);
	ASSERT_EQ(lines.size(), 1u);
	EXPECT_EQ(lines[0], "2 J 2 DoomImp TROO B 65538 3 32768 1 2 3");
}

TEST(SimJournal, ActorsGoneAreEndedInSerialOrderAndForgotten)
{
	JournalLooks last;
	ComputeJournalLines(1, { Actor(9, Look()), Actor(3, Look()), Actor(4, Look()) }, last);
	const std::vector<std::string> lines = ComputeJournalLines(2, { Actor(4, Look()), Actor(10, Look()) }, last);
	ASSERT_EQ(lines.size(), 3u);
	EXPECT_EQ(lines[0], "2 J 10 DoomImp TROO A 65538 3 32768 1 2 3");
	EXPECT_EQ(lines[1], "2 X 3");
	EXPECT_EQ(lines[2], "2 X 9");
	EXPECT_EQ(last.size(), 2u);
	EXPECT_EQ(last.count(9), 0u);
}

TEST(SimJournal, FramesPastTheLettersAreWrittenAsNumbers)
{
	JournalLooks last;
	const std::vector<std::string> lines = ComputeJournalLines(0, { Actor(1, Look(28)), Actor(2, Look(29)), Actor(3, Look(-1)) }, last);
	ASSERT_EQ(lines.size(), 3u);
	EXPECT_EQ(lines[0], "0 J 1 DoomImp TROO ] 65538 3 32768 1 2 3");
	EXPECT_EQ(lines[1], "0 J 2 DoomImp TROO #29 65538 3 32768 1 2 3");
	EXPECT_EQ(lines[2], "0 J 3 DoomImp TROO #-1 65538 3 32768 1 2 3");
}

TEST(SimJournal, AHitLineNamesEachActorWithItsSerial)
{
	DamageOutcome d{ "DoomImp", "DoomImpBall", "DoomPlayer", "Fire", 4, 7, 1, 10, -20, 30, 24, 12, 48, 0x41 };
	EXPECT_EQ(ComputeDamageLine(35, d), "35 d DoomImp#4 10 -20 30 24 12 48 Fire 41 DoomImpBall#7 DoomPlayer#1");
}

TEST(SimJournal, AHitWithNoInflictorSourceOrTypeWritesDashes)
{
	DamageOutcome d{ "DoomImp", "", "", "", 4, 0, 0, 0, 0, 0, 1000, -1, 60, 0 };
	EXPECT_EQ(ComputeDamageLine(2, d), "2 d DoomImp#4 0 0 0 1000 -1 60 - 0 - -");
}
