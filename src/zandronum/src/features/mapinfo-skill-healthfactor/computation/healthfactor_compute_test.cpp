// [Doruk-Aksoy] Skill HealthFactor's share of a health pickup.
#include "healthfactor_compute.h"

#include <gtest/gtest.h>

using namespace zx;

TEST(HealthPickupAmount, ScalesByTheFactorRoundingDown)
{
	EXPECT_EQ(ComputeHealthPickupAmount(25, 65536), 25);
	EXPECT_EQ(ComputeHealthPickupAmount(25, 49152), 18);
	EXPECT_EQ(ComputeHealthPickupAmount(10, 131072), 20);
	EXPECT_EQ(ComputeHealthPickupAmount(65536, 131072), 131072);
}

TEST(HealthPickupAmount, GivesAtLeastOne)
{
	EXPECT_EQ(ComputeHealthPickupAmount(1, 32768), 1);
	EXPECT_EQ(ComputeHealthPickupAmount(5, 0), 1);
}
