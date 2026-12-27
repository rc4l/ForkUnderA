// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>

#include "features/hwrender/computation/skyportal_compute.h"

#include <cstddef>   // [Doruk-Aksoy] NULL

using namespace zx::hwrender;

// [rc4l] wdiex02's skybox camera, and the 2048-unit reach fua_dg_skyportal_reach defaults to.
static const float kCamX = 3584.f, kCamY = -2560.f, kReach = 2048.f;

// [rc4l] AOW03 (queue #34): the skybox pass judged its walls' facing, fog and flooded gaps from the player, thousands of units from its own camera.
TEST(SkyPortalReach, ThePortalPassMeasuresFromItsOwnCamera)
{
	const float player[3] = { -9913.f, 11098.f, 297.f }, portal[3] = { -4032.f, 8512.f, 72.f };
	float eye[3];
	ComputePassEye(true, player, portal, NULL, eye);
	EXPECT_EQ(-4032.f, eye[0]); EXPECT_EQ(8512.f, eye[1]); EXPECT_EQ(72.f, eye[2]);
	ComputePassEye(false, player, portal, NULL, eye);
	EXPECT_EQ(-9913.f, eye[0]); EXPECT_EQ(11098.f, eye[1]); EXPECT_EQ(297.f, eye[2]);
}

// [Doruk-Aksoy] A mirror or camera pass measures its fog and light from the eye it is drawn from, not the player, as UZDoom's portal and camera viewpoints do; a sky portal inside one still from its own camera.
TEST(SkyPortalReach, AMirrorPassMeasuresFromItsOwnEye)
{
	const float player[3] = { 256.f, 380.f, 41.f }, portal[3] = { -4032.f, 8512.f, 72.f }, mirror[3] = { 256.f, 644.f, 41.f };
	float eye[3];
	ComputePassEye(false, player, portal, mirror, eye);
	EXPECT_EQ(256.f, eye[0]); EXPECT_EQ(644.f, eye[1]); EXPECT_EQ(41.f, eye[2]);
	ComputePassEye(true, player, portal, mirror, eye);
	EXPECT_EQ(-4032.f, eye[0]); EXPECT_EQ(8512.f, eye[1]); EXPECT_EQ(72.f, eye[2]);
}

TEST(SkyPortalReach, TheRoomAroundTheCameraIsWithinReach)
{
	EXPECT_FALSE(ComputeBeyondSkyPortalReach(3072.f, 4096.f, -3072.f, -2048.f, kCamX, kCamY, kReach));
}

TEST(SkyPortalReach, AWallOverlappingTheEdgeIsWithinReach)
{
	EXPECT_FALSE(ComputeBeyondSkyPortalReach(5600.f, 9000.f, -2600.f, -2500.f, kCamX, kCamY, kReach));
}

TEST(SkyPortalReach, TheHarbourIsBeyondItOnEverySide)
{
	// [rc4l] The map the room sits beside, which is what the portal used to draw around its camera.
	EXPECT_TRUE(ComputeBeyondSkyPortalReach(-6400.f, -3264.f, -2240.f, -682.f, kCamX, kCamY, kReach));
	EXPECT_TRUE(ComputeBeyondSkyPortalReach(5700.f, 6000.f, -2600.f, -2500.f, kCamX, kCamY, kReach));
	EXPECT_TRUE(ComputeBeyondSkyPortalReach(3500.f, 3600.f, -5000.f, -4700.f, kCamX, kCamY, kReach));
	EXPECT_TRUE(ComputeBeyondSkyPortalReach(3500.f, 3600.f, -400.f, -100.f, kCamX, kCamY, kReach));
}

TEST(SkyPortalLeavesOut, AnUnwalkedPortalPassLeavesOutWhatIsBeyondItsReach)
{
	// [Doruk-Aksoy] The harbour's translucent glass, which the portal pass sorted and drew from inside its sealed room.
	EXPECT_TRUE(ComputeSkyPortalLeavesOut(true, false, kReach, -6400.f, -3264.f, -2240.f, -682.f, kCamX, kCamY));
	EXPECT_FALSE(ComputeSkyPortalLeavesOut(true, false, kReach, 3072.f, 4096.f, -3072.f, -2048.f, kCamX, kCamY));
}

TEST(SkyPortalLeavesOut, AWalkedPortalPassOrAnyOtherPassKeepsEverything)
{
	EXPECT_FALSE(ComputeSkyPortalLeavesOut(true, true, kReach, -6400.f, -3264.f, -2240.f, -682.f, kCamX, kCamY));
	EXPECT_FALSE(ComputeSkyPortalLeavesOut(false, false, kReach, -6400.f, -3264.f, -2240.f, -682.f, kCamX, kCamY));
}

TEST(SkyPortalLeavesOut, NoReachKeepsEverything)
{
	EXPECT_FALSE(ComputeSkyPortalLeavesOut(true, false, 0.f, -6400.f, -3264.f, -2240.f, -682.f, kCamX, kCamY));
}

TEST(SkyPortalPicture, ItIsOneToFourTimesSmallerThanTheFrame)
{
	EXPECT_EQ(ComputeSkyPortalDivisor(0), 1);
	EXPECT_EQ(ComputeSkyPortalDivisor(2), 2);
	EXPECT_EQ(ComputeSkyPortalDivisor(9), 4);
}

TEST(SkyPortalPicture, EveryPlaceAShaderNamesTheDivisorGetsTheNumber)
{
	EXPECT_EQ(ComputePictureDivShader("a / PICTURE_DIV + PICTURE_DIV", 2), "a / 2.0 + 2.0");
	EXPECT_EQ(ComputePictureDivShader("nothing", 3), "nothing");
}
