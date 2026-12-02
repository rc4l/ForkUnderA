// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/mbf21/computation/bossdeath_compute.h"

#include <gtest/gtest.h>

using namespace zx::mbf21;

namespace {
BossDeathInput None() { return BossDeathInput{}; }
}

TEST(BossDeath, ALevelWithOnlyAnE1M8KeyHasABossSpecial)
{
	BossDeathInput in = None();
	EXPECT_FALSE(ComputeLevelHasBossSpecial(in));
	in.e1m8 = true;
	EXPECT_TRUE(ComputeLevelHasBossSpecial(in));
	BossDeathInput old = None();
	old.sorcerer2 = true;
	EXPECT_TRUE(ComputeLevelHasBossSpecial(old));
}

// [Doruk-Aksoy] MBF21: the flag is the role, so a flagged monster of any kind qualifies and a stock boss without it does not.
TEST(BossDeath, TheE1M8KeyAnswersTheFlagNotTheType)
{
	BossDeathInput in = None();
	in.e1m8 = true;
	in.isBaron = true;
	EXPECT_FALSE(ComputeBossDeathQualifies(in));
	in.e1m8Boss = true;
	EXPECT_TRUE(ComputeBossDeathQualifies(in));
	BossDeathInput other = None();
	other.e4m6 = true;
	other.e4m6Boss = true;
	EXPECT_TRUE(ComputeBossDeathQualifies(other));
	other.e4m6Boss = false;
	other.e4m8Boss = true;
	EXPECT_FALSE(ComputeBossDeathQualifies(other));
}

TEST(BossDeath, EachEpisodeKeyAnswersItsOwnFlag)
{
	BossDeathInput in = None();
	in.e2m8 = in.e3m8 = in.e4m8 = true;
	EXPECT_FALSE(ComputeBossDeathQualifies(in));
	in.e2m8Boss = true;
	EXPECT_TRUE(ComputeBossDeathQualifies(in));
	in.e2m8Boss = false;
	in.e3m8Boss = true;
	EXPECT_TRUE(ComputeBossDeathQualifies(in));
	in.e3m8Boss = false;
	in.e4m8Boss = true;
	EXPECT_TRUE(ComputeBossDeathQualifies(in));
}

TEST(BossDeath, Map07AnswersEitherFlag)
{
	BossDeathInput in = None();
	in.map07 = true;
	EXPECT_FALSE(ComputeBossDeathQualifies(in));
	in.map07Boss2 = true;
	EXPECT_TRUE(ComputeBossDeathQualifies(in));
	in.map07Boss2 = false;
	in.map07Boss1 = true;
	EXPECT_TRUE(ComputeBossDeathQualifies(in));
}

// [Doruk-Aksoy] The older specials stay by type, as UZDoom keeps them; a flag alone does not answer them.
TEST(BossDeath, TheOlderSpecialsAnswerTheType)
{
	struct Case { bool BossDeathInput::*level; bool BossDeathInput::*type; };
	const Case cases[] = {
		{ &BossDeathInput::bruiser, &BossDeathInput::isBaron },
		{ &BossDeathInput::cyborg, &BossDeathInput::isCyberdemon },
		{ &BossDeathInput::spider, &BossDeathInput::isSpiderMastermind },
		{ &BossDeathInput::head, &BossDeathInput::isIronlich },
		{ &BossDeathInput::minotaur, &BossDeathInput::isMinotaur },
		{ &BossDeathInput::sorcerer2, &BossDeathInput::isSorcerer2 },
	};
	for (const Case &c : cases)
	{
		BossDeathInput in = None();
		in.*c.level = true;
		in.e1m8Boss = in.e2m8Boss = true;
		EXPECT_FALSE(ComputeBossDeathQualifies(in));
		in.*c.type = true;
		EXPECT_TRUE(ComputeBossDeathQualifies(in));
	}
}

TEST(BossDeath, AnyBossDeathQualifiesAnything)
{
	BossDeathInput in = None();
	in.anyBossDeath = true;
	EXPECT_TRUE(ComputeBossDeathQualifies(in));
}

TEST(BossDeath, Map07FloorsFollowTheFlagsOrOneReplacement)
{
	Map07Actions a = ComputeMap07Actions(true, false, false);
	EXPECT_TRUE(a.lower666);
	EXPECT_FALSE(a.raise667);
	a = ComputeMap07Actions(false, true, false);
	EXPECT_FALSE(a.lower666);
	EXPECT_TRUE(a.raise667);
	a = ComputeMap07Actions(false, false, true);
	EXPECT_TRUE(a.lower666);
	EXPECT_TRUE(a.raise667);
	a = ComputeMap07Actions(false, false, false);
	EXPECT_FALSE(a.lower666 || a.raise667);
}
