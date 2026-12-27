// [Doruk-Aksoy] features/tic-pain: which victims a tic's hits hurt, and which hit each of them feels.
#include "features/tic-pain/computation/ticpain_compute.h"

#include <climits>
#include <vector>

#include <gtest/gtest.h>

using namespace zx::ticpain;

namespace {

const int kFirst = 0, kSecond = 0;
const int kThreshold = 40;
using Pains = std::vector<size_t>;

TicHit Hit(int damage, const void *victim = &kFirst, bool painful = true, bool flinched = false)
{
	return { victim, kThreshold, damage, painful, flinched };
}

}

TEST(TicPain, OnlyAThresholdAboveZeroWaitsForTheTic)
{
	EXPECT_TRUE(ComputeWaitsForTic(1));
	EXPECT_FALSE(ComputeWaitsForTic(0));
	EXPECT_FALSE(ComputeWaitsForTic(-5));
}

TEST(TicPain, NoHitsHurtNobody)
{
	EXPECT_EQ(Pains{}, ComputeTicPains({}));
}

TEST(TicPain, SevenPelletsBelowTheThresholdHurtOnceTogether)
{
	EXPECT_EQ(Pains{ 0 }, ComputeTicPains(std::vector<TicHit>(7, Hit(10))));
}

TEST(TicPain, TheWholeTicMustReachTheThreshold)
{
	EXPECT_EQ(Pains{ 0 }, ComputeTicPains(std::vector<TicHit>(4, Hit(10))));
	EXPECT_EQ(Pains{ 0 }, ComputeTicPains({ Hit(kThreshold) }));
	EXPECT_EQ(Pains{}, ComputeTicPains({ Hit(kThreshold - 1) }));
	EXPECT_EQ(Pains{}, ComputeTicPains(std::vector<TicHit>(3, Hit(13))));
}

TEST(TicPain, TheHardestPainfulHitIsTheOneFelt)
{
	EXPECT_EQ(Pains{ 1 }, ComputeTicPains({ Hit(10), Hit(30), Hit(30), Hit(90, &kFirst, false) }));
}

TEST(TicPain, PainlessDamageCountsInAnyOrderButNeverHurtsAlone)
{
	EXPECT_EQ(Pains{}, ComputeTicPains({ Hit(100, &kFirst, false) }));
	EXPECT_EQ(Pains{ 1 }, ComputeTicPains({ Hit(100, &kFirst, false), Hit(5) }));
	EXPECT_EQ(Pains{ 0 }, ComputeTicPains({ Hit(5), Hit(100, &kFirst, false) }));
}

TEST(TicPain, AVictimThatFlinchedAlreadyIsOwedNothing)
{
	EXPECT_EQ(Pains{}, ComputeTicPains({ Hit(1, &kFirst, true, true), Hit(100) }));
}

TEST(TicPain, EachVictimIsJudgedAloneInTheOrderFirstHit)
{
	EXPECT_EQ((Pains{ 0, 1 }), ComputeTicPains({ Hit(30, &kSecond), Hit(25), Hit(20, &kSecond), Hit(20) }));
	EXPECT_EQ(Pains{}, ComputeTicPains({ Hit(30, &kSecond), Hit(30) }));
}

TEST(TicPain, AVictimGoneBeforeTheTicEndsIsSkipped)
{
	EXPECT_EQ(Pains{}, ComputeTicPains({ Hit(100, nullptr) }));
}

TEST(TicPain, HugeHitsDoNotOverflow)
{
	EXPECT_EQ(Pains{ 0 }, ComputeTicPains({ Hit(INT_MAX), Hit(INT_MAX) }));
}
