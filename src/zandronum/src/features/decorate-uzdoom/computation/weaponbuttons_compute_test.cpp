#include "weaponbuttons_compute.h"

#include <gtest/gtest.h>

namespace {

// [Doruk-Aksoy] UZDoom's table: zoom, reload, then user 1-4, each with its WRF_ flag, WF_ bit and button.
const WeaponButtonCheck kChecks[] = {
	{ 32, 1 << 6, 1 << 7 },
	{ 16, 1 << 5, 1 << 6 },
	{ 128, 1 << 8, 1 << 21 },
	{ 256, 1 << 9, 1 << 22 },
	{ 512, 1 << 10, 1 << 23 },
	{ 1024, 1 << 11, 1 << 24 },
};
const int kCount = 6;

} // namespace

TEST(WeaponButtonsCompute, ReadyFlagsAllowOnlyTheirOwnButtons)
{
	EXPECT_EQ(ComputeReadyButtonStates(kChecks, kCount, 0), 0);
	EXPECT_EQ(ComputeReadyButtonStates(kChecks, kCount, 1 | 2 | 4 | 8 | 64), 0);
	EXPECT_EQ(ComputeReadyButtonStates(kChecks, kCount, 16), 1 << 5);
	EXPECT_EQ(ComputeReadyButtonStates(kChecks, kCount, 32 | 128 | 1024), (1 << 6) | (1 << 8) | (1 << 11));
	EXPECT_EQ(ComputeReadyButtonStates(kChecks, kCount, 2047), ComputeAllButtonStates(kChecks, kCount));
	EXPECT_EQ(ComputeAllButtonStates(kChecks, kCount), 0xf60);
}

TEST(WeaponButtonsCompute, TheFirstAllowedHeldButtonWinsAndLaterOnesFollow)
{
	const int all = ComputeAllButtonStates(kChecks, kCount);
	EXPECT_EQ(ComputeNextButtonCheck(kChecks, kCount, 0, all, 0), -1);
	EXPECT_EQ(ComputeNextButtonCheck(kChecks, kCount, 0, 0, -1), -1);
	EXPECT_EQ(ComputeNextButtonCheck(kChecks, kCount, 0, all, (1 << 6) | (1 << 7)), 0);
	EXPECT_EQ(ComputeNextButtonCheck(kChecks, kCount, 1, all, (1 << 6) | (1 << 7)), 1);
	EXPECT_EQ(ComputeNextButtonCheck(kChecks, kCount, 2, all, (1 << 6) | (1 << 7)), -1);
	EXPECT_EQ(ComputeNextButtonCheck(kChecks, kCount, 0, 1 << 9, (1 << 21) | (1 << 22)), 3);
	EXPECT_EQ(ComputeNextButtonCheck(kChecks, kCount, -5, 1 << 11, 1 << 24), 5);
	EXPECT_EQ(ComputeNextButtonCheck(kChecks, kCount, kCount, all, -1), -1);
}
