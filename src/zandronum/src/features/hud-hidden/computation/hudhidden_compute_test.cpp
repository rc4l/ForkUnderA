#include <gtest/gtest.h>

#include "hudhidden_compute.h"

using namespace zx::hudhidden;

namespace {

TEST(HudHidden, PartsAreTheOnesTheEngineKnows)
{
	EXPECT_EQ(ComputeHiddenParts(kCoopInfo, true), kCoopInfo);
	EXPECT_EQ(ComputeHiddenParts(kCoopInfo | kTargetName, true), kAllParts);
	EXPECT_EQ(ComputeHiddenParts(0, true), 0);
	// [Doruk-Aksoy] Bits no part has yet are dropped, so a later part is never hidden by a mod written before it.
	EXPECT_EQ(ComputeHiddenParts(-1, true), kAllParts);
	EXPECT_EQ(ComputeHiddenParts(0x100 | kTargetName, true), kTargetName);
}

TEST(HudHidden, AMachineWithoutAHudHidesNothing)
{
	EXPECT_EQ(ComputeHiddenParts(kAllParts, false), 0);
}

TEST(HudHidden, EachPartReadsItsOwnBit)
{
	EXPECT_TRUE(ComputePartHidden(kCoopInfo, kCoopInfo));
	EXPECT_FALSE(ComputePartHidden(kCoopInfo, kTargetName));
	EXPECT_TRUE(ComputePartHidden(kAllParts, kTargetName));
	EXPECT_FALSE(ComputePartHidden(0, kCoopInfo));
}

TEST(HudHidden, NumbersAreFixed)
{
	// [Doruk-Aksoy] Mods compile these numbers in, so they never move.
	EXPECT_EQ(kSetHudHidden, 24080);
	EXPECT_EQ(kCoopInfo, 1);
	EXPECT_EQ(kTargetName, 2);
}

} // namespace
