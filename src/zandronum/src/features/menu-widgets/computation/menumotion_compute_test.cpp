// [rc4l] Tests for menumotion_compute: a menu is in use for half a second after input, and a list glides to its place and stops there.

#include "gtest/gtest.h"
#include "features/menu-widgets/computation/menumotion_compute.h"

using namespace zx;

TEST(MenuInUse, ForHalfASecondAfterInput)
{
	EXPECT_TRUE(ComputeMenuInUse(1000, 1000));
	EXPECT_TRUE(ComputeMenuInUse(1499, 1000));
	EXPECT_FALSE(ComputeMenuInUse(1500, 1000));
	// [rc4l] The clock wrapped between them.
	EXPECT_TRUE(ComputeMenuInUse(50, 0xFFFFFFF0u));
}

TEST(StepGlide, StartsWhereTheListIs)
{
	Glide glide;
	EXPECT_EQ(300, StepGlide(glide, 300, 5000, 100));
}

TEST(StepGlide, ClosesInAndStops)
{
	Glide glide;
	StepGlide(glide, 0, 0, 1000);
	const int first = StepGlide(glide, 100, 10, 1000);
	EXPECT_GT(first, 0);
	EXPECT_LT(first, 50);
	const int second = StepGlide(glide, 100, 40, 1000);
	EXPECT_GT(second, first);
	EXPECT_LT(second, 100);
	EXPECT_EQ(100, StepGlide(glide, 100, 400, 1000));
	EXPECT_EQ(100, StepGlide(glide, 100, 401, 1000));
}

TEST(StepGlide, IsTheSameDistanceInOneStepOrTwo)
{
	Glide one, two;
	StepGlide(one, 0, 0, 1000);
	StepGlide(two, 0, 0, 1000);
	StepGlide(two, 100, 15, 1000);
	EXPECT_EQ(StepGlide(one, 100, 30, 1000), StepGlide(two, 100, 30, 1000));
}

TEST(StepGlide, ALongJumpStartsNoFurtherThanItsReach)
{
	Glide glide;
	StepGlide(glide, 0, 0, 100);
	EXPECT_EQ(9900, StepGlide(glide, 10000, 0, 100));
	EXPECT_EQ(100, StepGlide(glide, 0, 0, 100));
}
