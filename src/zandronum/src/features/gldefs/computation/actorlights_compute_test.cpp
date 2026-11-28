// [Doruk-Aksoy] Tests for actorlights_compute: idle only when nothing of the class or the state can light the actor.
#include <gtest/gtest.h>

#include "features/gldefs/computation/actorlights_compute.h"

using namespace zx::gldefs;

// [Doruk-Aksoy] An unlit class on an unlit state has nothing to attach or put out.
TEST(ComputeActorLightsIdle, UnlitClassAndStateIsIdle)
{
	EXPECT_TRUE(ComputeActorLightsIdle(false, 0, false));
	EXPECT_TRUE(ComputeActorLightsIdle(false, -1, false));
}

// [Doruk-Aksoy] Any one of associations, a state light or a light once given makes the call do its work.
TEST(ComputeActorLightsIdle, AnyLightSourceIsWork)
{
	EXPECT_FALSE(ComputeActorLightsIdle(true, 0, false));
	EXPECT_FALSE(ComputeActorLightsIdle(false, 1, false));
	EXPECT_FALSE(ComputeActorLightsIdle(false, 0, true));
	EXPECT_FALSE(ComputeActorLightsIdle(true, 3, true));
}

// [Doruk-Aksoy] Measured 2026-11-28: 85-90% of state changes reapplied the definition a light already held, and a skipped reapply is exact only while the settings it reads stay.
TEST(ComputeReappliesLight, OnlyANewDefinitionOrSettingReapplies)
{
	EXPECT_FALSE(ComputeReappliesLight(true, true));
	EXPECT_TRUE(ComputeReappliesLight(false, true));
	EXPECT_TRUE(ComputeReappliesLight(true, false));
	EXPECT_TRUE(ComputeReappliesLight(false, false));
}
