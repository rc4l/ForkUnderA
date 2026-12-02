// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

#include "cosmetic_compute.h"
#include <gtest/gtest.h>

using namespace zx::netsnapshot;

// [Kaori-Chani] A_Tracer's smoke from a networked tracer: its mirror makes the same smoke, so the
// server's copy would be a second one.
TEST(SnapshotCosmetic, AFixedActionOfANetworkedActorIsTheClientsAlone)
{
	EXPECT_TRUE(ComputeCosClientMakes(true, true));
}

// [Kaori-Chani] With no client copy running the action, or any other action, the server's copy is
// what the client sees, so it keeps its NetID or its event.
TEST(SnapshotCosmetic, AnythingElseStaysTheServers)
{
	EXPECT_FALSE(ComputeCosClientMakes(true, false)) << "no client copy runs the action";
	EXPECT_FALSE(ComputeCosClientMakes(false, true)) << "an action whose spawns travel";
	EXPECT_FALSE(ComputeCosClientMakes(false, false));
}
