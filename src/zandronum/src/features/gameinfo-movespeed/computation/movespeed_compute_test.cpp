#include <gtest/gtest.h>

#include "features/gameinfo-movespeed/computation/movespeed_compute.h"

using namespace zx::movespeed;

// [Doruk-Aksoy] A tier's move scales with turbo and truncates as the callback's int cast does.
TEST(MoveSpeed, TierMove)
{
	EXPECT_EQ(ComputeTierMove(0x32, 100.f), 0x32);
	EXPECT_EQ(ComputeTierMove(0x19, 150.f), 37);
	EXPECT_EQ(ComputeTierMove(0x40, 100.f), 0x40);
}

// [Doruk-Aksoy] Doom's speeds keep Zandronum's threshold, and a mod's faster running move raises it.
TEST(MoveSpeed, TurboThreshold)
{
	EXPECT_EQ(ComputeTurboThreshold(0x32, 0x28), kTurboThreshold);
	EXPECT_EQ(ComputeTurboThreshold(0x20, 0x20), kTurboThreshold);
	EXPECT_EQ(ComputeTurboThreshold(0x40, 0x28), 0x40 * 256);
	EXPECT_EQ(ComputeTurboThreshold(0x32, 0x48), 0x48 * 256);
}
