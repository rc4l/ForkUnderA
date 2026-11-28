// [Doruk-Aksoy] Tests for linkradius_compute: a light keeps its linked radius while it shrinks a little, and takes the wanted one otherwise.
#include <gtest/gtest.h>

#include <cstdint>

#include "features/dynlights/computation/linkradius_compute.h"

using namespace zx::dynlights;

namespace {

constexpr int64_t kUnit = int64_t(1) << 16;

// [Doruk-Aksoy] A light that grows, or its first link, takes the wanted radius at once.
TEST(ComputeLinkRadius, GrowingTakesTheWantedRadius)
{
	EXPECT_EQ(ComputeLinkRadius(80 * kUnit, 64 * kUnit, true, kLinkShrinkPercent), 80 * kUnit);
	EXPECT_EQ(ComputeLinkRadius(64 * kUnit, 0, true, kLinkShrinkPercent), 64 * kUnit);
	EXPECT_EQ(ComputeLinkRadius(64 * kUnit, 64 * kUnit, true, kLinkShrinkPercent), 64 * kUnit);
}

// [Doruk-Aksoy] Shrinking to 75% or more of the linked radius keeps it; below that takes the wanted one.
TEST(ComputeLinkRadius, ShrinkingKeepsTheLinkedRadiusDownToTheShare)
{
	EXPECT_EQ(ComputeLinkRadius(48 * kUnit, 64 * kUnit, true, kLinkShrinkPercent), 64 * kUnit);
	EXPECT_EQ(ComputeLinkRadius(60 * kUnit, 64 * kUnit, true, kLinkShrinkPercent), 64 * kUnit);
	EXPECT_EQ(ComputeLinkRadius(47 * kUnit, 64 * kUnit, true, kLinkShrinkPercent), 47 * kUnit);
	EXPECT_EQ(ComputeLinkRadius(0, 64 * kUnit, true, kLinkShrinkPercent), 0);
}

// [Doruk-Aksoy] With keeping off (r_lights_size under 1, where a kept surface would be lit) every change takes the wanted radius.
TEST(ComputeLinkRadius, KeepingOffTakesTheWantedRadius)
{
	EXPECT_EQ(ComputeLinkRadius(60 * kUnit, 64 * kUnit, false, kLinkShrinkPercent), 60 * kUnit);
	EXPECT_EQ(ComputeLinkRadius(80 * kUnit, 64 * kUnit, false, kLinkShrinkPercent), 80 * kUnit);
}

}
