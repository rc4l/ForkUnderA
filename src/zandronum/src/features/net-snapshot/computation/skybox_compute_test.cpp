// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

#include "skybox_compute.h"
#include <gtest/gtest.h>

using namespace zx::netsnapshot;

// [Kaori-Chani] Only a present viewpoint with a net id, not a stack point, goes by its id.
TEST(SnapshotSkybox, WireIdIsAViewpointsNetIdAlone)
{
	EXPECT_EQ(0, ComputeSkyboxWireID(false, false, 12));
	EXPECT_EQ(0, ComputeSkyboxWireID(true, true, 12));
	EXPECT_EQ(0, ComputeSkyboxWireID(true, false, 0));
	EXPECT_EQ(0, ComputeSkyboxWireID(true, false, 0x10000));
	EXPECT_EQ(12, ComputeSkyboxWireID(true, false, 12));
	EXPECT_EQ(0xFFFF, ComputeSkyboxWireID(true, false, 0xFFFF));
}

// [Kaori-Chani] A sector with nothing to say stays out of the table; a plane or a bit puts it in.
TEST(SnapshotSkybox, SectorSendsWhenAPlaneOrABitHolds)
{
	EXPECT_FALSE(ComputeSectorSkyboxSends(0, 0, false, false));
	EXPECT_TRUE(ComputeSectorSkyboxSends(7, 0, false, false));
	EXPECT_TRUE(ComputeSectorSkyboxSends(0, 7, false, false));
	EXPECT_TRUE(ComputeSectorSkyboxSends(0, 0, true, false));
	EXPECT_TRUE(ComputeSectorSkyboxSends(0, 0, false, true));
}

// [Kaori-Chani] A plane keeps one viewpoint, the latest; a 0 keeps nothing and leaves the plane.
TEST(SnapshotSkybox, KeepReplacesAPlanesViewpointAndIgnoresZero)
{
	std::vector<SkyboxPlaneKept> kept;
	ComputeKeepSkyboxPlane(kept, 3, true, 7);
	ComputeKeepSkyboxPlane(kept, 3, false, 7);
	ComputeKeepSkyboxPlane(kept, 4, true, 0);
	ASSERT_EQ(2u, kept.size());
	ComputeKeepSkyboxPlane(kept, 3, true, 9);
	ASSERT_EQ(2u, kept.size());
	EXPECT_EQ(9, kept[0].netID);
	EXPECT_EQ(7, kept[1].netID);
}

// [Kaori-Chani] The planes one net id holds, in the order they were kept.
TEST(SnapshotSkybox, PlanesOfANetIdAlone)
{
	std::vector<SkyboxPlaneKept> kept;
	ComputeKeepSkyboxPlane(kept, 0, true, 5);
	ComputeKeepSkyboxPlane(kept, 1, true, 6);
	ComputeKeepSkyboxPlane(kept, 0, false, 5);
	const std::vector<SkyboxPlaneKept> planes = ComputeSkyboxPlanesOf(kept, 5);
	ASSERT_EQ(2u, planes.size());
	EXPECT_TRUE((planes[0].sector == 0) && planes[0].ceiling);
	EXPECT_TRUE((planes[1].sector == 0) && !planes[1].ceiling);
	EXPECT_TRUE(ComputeSkyboxPlanesOf(kept, 8).empty());
}
