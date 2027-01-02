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

TEST(StepGlide, WaitsWhileItIsPressed)
{
	Glide glide;
	EXPECT_EQ(40, StepGlide(glide, 40, 1000, 200, true));
	StepGlide(glide, 90, 1010, 200);
	const int at = StepGlide(glide, 90, 1030, 200);
	EXPECT_GT(at, 40);
	EXPECT_LT(at, 90);
	EXPECT_EQ(at, StepGlide(glide, 90, 1200, 200, true));
	EXPECT_EQ(at, StepGlide(glide, 90, 1400, 200, true));
	EXPECT_EQ(90, StepGlide(glide, 90, 2400, 200));
}

TEST(StepGlide, APressDoesNotKeepItFromSomewhereNew)
{
	Glide glide;
	StepGlide(glide, 40, 1000, 200);
	StepGlide(glide, 90, 1010, 200);
	EXPECT_EQ(20, StepGlide(glide, 20, 3000, 200, true));
}

TEST(ShiftedRows, AreTheListsOwnAtRest)
{
	const RowSpan rows = ComputeShiftedRows(3, 10, 40, 0, 20.0);
	EXPECT_EQ(3, rows.first);
	EXPECT_EQ(13, rows.end);
	EXPECT_EQ(4, ComputeShiftedRows(0, 10, 4, 0, 20.0).end);
	EXPECT_EQ(0, ComputeShiftedRows(0, 10, 0, 0, 20.0).end);
}

TEST(ShiftedRows, TakeInTheOnesStillPassing)
{
	const RowSpan down = ComputeShiftedRows(6, 10, 40, 41, 20.0);
	EXPECT_EQ(3, down.first);
	EXPECT_EQ(16, down.end);

	const RowSpan up = ComputeShiftedRows(6, 10, 40, -20, 20.0);
	EXPECT_EQ(6, up.first);
	EXPECT_EQ(17, up.end);

	EXPECT_EQ(0, ComputeShiftedRows(1, 10, 40, 90, 20.0).first);
	EXPECT_EQ(12, ComputeShiftedRows(2, 10, 12, -90, 20.0).end);
}
