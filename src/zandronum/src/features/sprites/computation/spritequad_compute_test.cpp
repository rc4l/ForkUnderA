// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/sprites/computation/spritequad_compute.h"

#include <gtest/gtest.h>
#include <math.h>

using namespace zx::sprites;

TEST(SpriteQuad, AMirroredFrameFlipsAboutTheOriginAndSwapsItsU)
{
	const SpriteRect frame = { -10.f, 40.f, 30.f, 50.f };
	float ul = 0.f, ur = 0.f;
	SpriteRect r = ComputeSpriteRect(frame, 0.1f, 0.9f, false, 2.f, 0.5f, ul, ur);
	EXPECT_EQ(r.left, -20.f); EXPECT_EQ(r.width, 60.f);
	EXPECT_EQ(r.top, 20.f);   EXPECT_EQ(r.height, 25.f);
	EXPECT_EQ(ul, 0.9f);      EXPECT_EQ(ur, 0.1f);   // [rc4l] unmirrored, GL draws the left side with the right u
	r = ComputeSpriteRect(frame, 0.1f, 0.9f, true, 1.f, 1.f, ul, ur);
	EXPECT_EQ(r.left, -20.f);   // [rc4l] -width - left
	EXPECT_EQ(ul, 0.1f);      EXPECT_EQ(ur, 0.9f);
}

TEST(SpriteQuad, AFaceSpriteSpansItsWidthAcrossTheViewVector)
{
	// [rc4l] A 32-wide frame centred on its origin, 56 tall with its top 56 above it, seen looking north.
	const SpriteRect r = { -16.f, 56.f, 32.f, 56.f };
	const SpriteEdges e = ComputeSpriteEdges(100.f, 200.f, 0.f, r, false, 0.f, 1.f);
	EXPECT_EQ(e.z1, -56.f);   // [rc4l] z1 = z - top, as GL writes it
	EXPECT_EQ(e.z2, -112.f);
	EXPECT_EQ(e.x1, 100.f + 16.f);
	EXPECT_EQ(e.x2, 100.f - 16.f);
	EXPECT_EQ(e.y1, 200.f);
	EXPECT_EQ(e.y2, 200.f);
}

TEST(SpriteQuad, AWallSpriteTurnsTheOtherWay)
{
	const SpriteRect r = { -16.f, 0.f, 32.f, 10.f };
	const SpriteEdges e = ComputeSpriteEdges(0.f, 0.f, 0.f, r, true, 1.f, 0.f);
	EXPECT_EQ(e.x1, 0.f);
	EXPECT_EQ(e.y1, 16.f);
	EXPECT_EQ(e.y2, -16.f);
}

TEST(SpriteQuad, APlainBillboardKeepsItsEdges)
{
	const SpriteEdges e = { 1.f, 2.f, 3.f, 4.f, 10.f, 5.f };
	float c[4][3];
	ComputeSpriteCorners(e, false, false, 0.f, 0.f, 0.f, nullptr, 1.f, nullptr, c);
	EXPECT_EQ(c[0][0], 1.f); EXPECT_EQ(c[0][1], 10.f); EXPECT_EQ(c[0][2], 2.f);
	EXPECT_EQ(c[1][0], 3.f); EXPECT_EQ(c[1][1], 10.f); EXPECT_EQ(c[1][2], 4.f);
	EXPECT_EQ(c[2][0], 1.f); EXPECT_EQ(c[2][1], 5.f);  EXPECT_EQ(c[2][2], 2.f);
	EXPECT_EQ(c[3][0], 3.f); EXPECT_EQ(c[3][1], 5.f);  EXPECT_EQ(c[3][2], 4.f);
}

TEST(SpriteQuad, AnXYBillboardTiltsWithThePitchAboutItsCentre)
{
	const SpriteEdges e = { -8.f, 0.f, 8.f, 0.f, 20.f, 0.f };
	float c[4][3];
	ComputeSpriteCorners(e, true, false, 90.f, 0.f, 0.f, nullptr, 1.f, nullptr, c);
	// [rc4l] No pitch: nothing moves.
	EXPECT_NEAR(c[0][1], 20.f, 1e-4f);
	EXPECT_NEAR(c[3][1], 0.f, 1e-4f);
	ComputeSpriteCorners(e, true, false, 180.f, 30.f, 0.f, nullptr, 1.f, nullptr, c);
	// [rc4l] Pitched, the top and bottom swing towards and away from the eye, and the centre stays.
	EXPECT_NEAR((c[0][1] + c[3][1]) * 0.5f, 10.f, 1e-4f);
	EXPECT_GT(fabsf(c[0][2] - c[2][2]), 1.f);
}

TEST(SpriteQuad, ARolledSpriteTurnsAboutTheSightLine)
{
	const SpriteEdges e = { -8.f, 0.f, 8.f, 0.f, 8.f, -8.f };
	float c[4][3];
	ComputeSpriteCorners(e, false, true, 180.f, 0.f, 90.f, nullptr, 1.f, nullptr, c);
	// [rc4l] A quarter turn takes the top-left corner to where a side was.
	EXPECT_NEAR(fabsf(c[0][0]) + fabsf(c[0][1]), 16.f, 1e-3f);
	EXPECT_NEAR(c[0][2], 0.f, 1e-3f);
}

// [Doruk-Aksoy] uzdoom@cc8d84cd: a sprite standing on its origin, rolled a quarter turn about that origin, lies on its side at the origin's height; about its middle it stays centred where it was.
TEST(SpriteQuad, ARollTurnsAboutTheOriginUnlessAboutTheMiddle)
{
	const SpriteEdges e = { -8.f, 0.f, 8.f, 0.f, 32.f, 0.f };
	const float origin[3] = { 0.f, 0.f, 0.f };
	float c[4][3];
	ComputeSpriteCorners(e, false, true, 180.f, 0.f, 90.f, origin, 1.f, nullptr, c);
	float zMid = 0.f;
	for (int i = 0; i < 4; i++) zMid += c[i][1] * 0.25f;
	EXPECT_NEAR(zMid, 0.f, 1e-3f);
	ComputeSpriteCorners(e, false, true, 180.f, 0.f, 90.f, nullptr, 1.f, nullptr, c);
	zMid = 0.f;
	for (int i = 0; i < 4; i++) zMid += c[i][1] * 0.25f;
	EXPECT_NEAR(zMid, 16.f, 1e-3f);
	// [Doruk-Aksoy] No roll: the origin moves nothing, the XY tilt staying about the middle.
	float d[4][3];
	ComputeSpriteCorners(e, true, false, 180.f, 30.f, 0.f, origin, 1.f, nullptr, c);
	ComputeSpriteCorners(e, true, false, 180.f, 30.f, 0.f, nullptr, 1.f, nullptr, d);
	for (int i = 0; i < 4; i++) for (int k = 0; k < 3; k++) EXPECT_EQ(c[i][k], d[i][k]);
}

// [Doruk-Aksoy] The map y of a rolled sprite's top edge's middle, seen by a viewer at viewX on the x axis looking along it.
static float TopLeanY(float viewX, const AngledRoll *angled)
{
	const float viewYaw = viewX < 0.f ? 270.f : 90.f;   // [Doruk-Aksoy] GL's yaw, 270 less the view's
	const float dirX = viewX < 0.f ? 1.f : -1.f;
	const SpriteRect r = { -8.f, 32.f, 16.f, 32.f };
	const SpriteEdges e = ComputeSpriteEdges(0.f, 0.f, 0.f, r, false, dirX, 0.f);
	const float origin[3] = { 0.f, 0.f, 0.f };
	float c[4][3];
	ComputeSpriteCorners(e, false, true, viewYaw, 0.f, 30.f, origin, 1.f, nullptr, c, angled);
	return (c[0][2] + c[1][2]) * 0.5f;
}

// [Doruk-Aksoy] uzdoom@19291c5e5c: a plain roll leans toward the same side of each viewer's screen, so the two sides of the actor see opposite leans; +ANGLEDROLL leans the same way on the map for both.
TEST(SpriteQuad, AnAngledRollLeansTheSameWayFromEitherSide)
{
	EXPECT_LT(TopLeanY(-100.f, nullptr) * TopLeanY(100.f, nullptr), 0.f);
	const AngledRoll front = { 0.0, -100.f, 0.f, 16.f }, back = { 0.0, 100.f, 0.f, 16.f };
	const float a = TopLeanY(-100.f, &front), b = TopLeanY(100.f, &back);
	EXPECT_GT(fabsf(a), 1.f);
	EXPECT_GT(a * b, 0.f);
}

TEST(SpriteQuad, AnAngledRollIsIgnoredByAnXYBillboardAndWithoutARoll)
{
	const SpriteEdges e = { -8.f, 0.f, 8.f, 0.f, 32.f, 0.f };
	const AngledRoll angled = { 45.0, -100.f, 0.f, 16.f };
	float c[4][3], d[4][3];
	ComputeSpriteCorners(e, true, true, 180.f, 20.f, 30.f, nullptr, 1.f, nullptr, c, &angled);
	ComputeSpriteCorners(e, true, true, 180.f, 20.f, 30.f, nullptr, 1.f, nullptr, d);
	for (int i = 0; i < 4; i++) for (int k = 0; k < 3; k++) EXPECT_EQ(c[i][k], d[i][k]);
	ComputeSpriteCorners(e, false, false, 180.f, 0.f, 30.f, nullptr, 1.f, nullptr, c, &angled);
	ComputeSpriteCorners(e, false, false, 180.f, 0.f, 30.f, nullptr, 1.f, nullptr, d);
	for (int i = 0; i < 4; i++) for (int k = 0; k < 3; k++) EXPECT_EQ(c[i][k], d[i][k]);
}

// [Doruk-Aksoy] Upside down about its own axis, it shows its back to a viewer off to its side and its front to one along the axis.
TEST(SpriteQuad, AnAngledRollIsBackfacedOnlyWhenTurnedAwayFromTheViewer)
{
	EXPECT_FALSE(ComputeAngledRollBackfaced(0.0, 100.0, 0.0, 0.0, 0.0));
	EXPECT_TRUE(ComputeAngledRollBackfaced(0.0, 100.0, 0.0, 0.0, 180.0));
	EXPECT_FALSE(ComputeAngledRollBackfaced(100.0, 0.0, 0.0, 0.0, 180.0));
}

TEST(SpriteQuad, AnAngledRollSortsByWhereTheLeaningSpriteReaches)
{
	float dx = 1.f, dy = 1.f;
	ComputeAngledRollSortShift(32.f, 0.f, 0.0, 0.0, dx, dy);
	EXPECT_NEAR(dx, 0.f, 1e-6f); EXPECT_NEAR(dy, 0.f, 1e-6f);
	ComputeAngledRollSortShift(32.f, 0.f, 0.0, 90.0, dx, dy);
	EXPECT_NEAR(dx, 0.f, 1e-4f); EXPECT_NEAR(dy, -16.f, 1e-4f);
	ComputeAngledRollSortShift(32.f, 0.f, 0.0, -90.0, dx, dy);
	EXPECT_NEAR(dx, 0.f, 1e-4f); EXPECT_NEAR(dy, 16.f, 1e-4f);
}

// [Doruk-Aksoy] uzdoom@7ef6fa97, cf8a04c4, 5895f9b1, fa467073: a rolled or +SQUAREPIXELS sprite is widened by the root of the stretch and shortened by it, keeping its area, unless +STRETCHPIXELS.
TEST(SpriteQuad, RolledAndSquarePixelSpritesUndoThePixelStretch)
{
	float sx = 0.f, sy = 0.f;
	EXPECT_TRUE(ComputeSpriteSquarePixels(true, false, false, 1.2f, sx, sy));
	EXPECT_FLOAT_EQ(sx, (float)(1.2 / sqrt(1.2)));
	EXPECT_FLOAT_EQ(sy, (float)(1.0 / sqrt(1.2)));
	EXPECT_NEAR(sx * sy, 1.f, 1e-6f);
	EXPECT_TRUE(ComputeSpriteSquarePixels(false, true, false, 1.2f, sx, sy));
	EXPECT_FLOAT_EQ(sx, (float)(1.2 / sqrt(1.2)));
	EXPECT_FALSE(ComputeSpriteSquarePixels(true, true, true, 1.2f, sx, sy));
	EXPECT_EQ(sx, 1.f); EXPECT_EQ(sy, 1.f);
	EXPECT_FALSE(ComputeSpriteSquarePixels(false, false, false, 1.2f, sx, sy));
	EXPECT_EQ(sx, 1.f); EXPECT_EQ(sy, 1.f);
}

// [Doruk-Aksoy] uzdoom@586e8995: a roll turns with the stretch undone, so a quarter turn lays a sprite's height across times the stretch and its width up over it.
TEST(SpriteQuad, ARollTurnsWithThePixelStretchUndone)
{
	const SpriteEdges e = { -8.f, 0.f, 8.f, 0.f, 32.f, 0.f };
	float c[4][3];
	ComputeSpriteCorners(e, false, true, 180.f, 0.f, 90.f, nullptr, 1.2f, nullptr, c);
	float lo[2] = { 1e9f, 1e9f }, hi[2] = { -1e9f, -1e9f };
	for (int i = 0; i < 4; i++) for (int k = 0; k < 2; k++) { lo[k] = fminf(lo[k], c[i][k]); hi[k] = fmaxf(hi[k], c[i][k]); }
	EXPECT_NEAR(hi[0] - lo[0], 32.f * 1.2f, 1e-3f);
	EXPECT_NEAR(hi[1] - lo[1], 16.f / 1.2f, 1e-3f);
	// [Doruk-Aksoy] Its origin stays the pivot, the offset taken outside the stretch.
	const float origin[3] = { 0.f, 0.f, 0.f };
	ComputeSpriteCorners(e, false, true, 180.f, 0.f, 90.f, origin, 1.2f, nullptr, c);
	float zMid = 0.f;
	for (int i = 0; i < 4; i++) zMid += c[i][1] * 0.25f;
	EXPECT_NEAR(zMid, 0.f, 1e-3f);
}

// [Doruk-Aksoy] uzdoom@111fd483: an XY billboard tilts with the stretch undone, its top swinging the stretch further towards the eye while its height shrinks as before.
TEST(SpriteQuad, AnXYBillboardTiltsWithThePixelStretchUndone)
{
	const SpriteEdges e = { -8.f, 0.f, 8.f, 0.f, 20.f, 0.f };
	float c[4][3], d[4][3];
	ComputeSpriteCorners(e, true, false, 180.f, 30.f, 0.f, nullptr, 1.f, nullptr, c);
	ComputeSpriteCorners(e, true, false, 180.f, 30.f, 0.f, nullptr, 1.2f, nullptr, d);
	EXPECT_NEAR(c[0][1] - c[2][1], d[0][1] - d[2][1], 1e-3f);
	EXPECT_NEAR(fabsf(d[0][0] - d[2][0]) + fabsf(d[0][2] - d[2][2]), 1.2f * (fabsf(c[0][0] - c[2][0]) + fabsf(c[0][2] - c[2][2])), 1e-3f);
	// [Doruk-Aksoy] Rolled as well, its offset to the origin sits inside the stretch, so the middle of a sprite standing on its origin, turned a quarter, lands 32/2 - 16/1.2 up, as UZDoom's.
	const SpriteEdges s = { -8.f, 0.f, 8.f, 0.f, 32.f, 0.f };
	const float origin[3] = { 0.f, 0.f, 0.f };
	ComputeSpriteCorners(s, true, true, 180.f, 0.f, 90.f, origin, 1.2f, nullptr, c);
	float zMid = 0.f;
	for (int i = 0; i < 4; i++) zMid += c[i][1] * 0.25f;
	EXPECT_NEAR(zMid, 16.f - 16.f / 1.2f, 1e-3f);
}

// [Doruk-Aksoy] uzdoom@2b56800d: unless forced, +BILLBOARDNOFACECAMERA turns the setting off, else +BILLBOARDFACECAMERA on; forced, the setting alone.
TEST(SpriteQuad, AnActorsFaceCameraFlagsOverrideTheSettingUnlessForced)
{
	EXPECT_FALSE(ComputeSpriteFacesCamera(false, false, false, false));
	EXPECT_TRUE(ComputeSpriteFacesCamera(true, false, false, false));
	EXPECT_TRUE(ComputeSpriteFacesCamera(false, false, true, false));
	EXPECT_FALSE(ComputeSpriteFacesCamera(true, false, false, true));
	EXPECT_FALSE(ComputeSpriteFacesCamera(true, false, true, true));
	EXPECT_FALSE(ComputeSpriteFacesCamera(false, true, true, false));
	EXPECT_TRUE(ComputeSpriteFacesCamera(true, true, false, true));
}

// [Doruk-Aksoy] Corner k's horizontal offset from the quad's middle, and the middle itself.
static void Middle(const float c[4][3], float &mx, float &mz, float &my)
{
	mx = mz = my = 0.f;
	for (int k = 0; k < 4; k++) { mx += c[k][0] * 0.25f; mz += c[k][1] * 0.25f; my += c[k][2] * 0.25f; }
}

// [Doruk-Aksoy] uzdoom@b3207871: facing the camera, a sprite off to the side turns about its middle until its width lies square to the camera's bearing; one straight ahead stays put.
TEST(SpriteQuad, AFaceCameraSpriteTurnsSquareToTheCamerasBearing)
{
	// [rc4l] Looking north (map angle 90, so GL's yaw 180) from the origin.
	const SpriteRect r = { -16.f, 56.f, 32.f, 56.f };
	const float camera[2] = { 0.f, 0.f };
	float plain[4][3], faced[4][3];
	const SpriteEdges ahead = ComputeSpriteEdges(0.f, 100.f, 0.f, r, false, 0.f, 1.f);
	ComputeSpriteCorners(ahead, false, false, 180.f, 0.f, 0.f, nullptr, 1.2f, nullptr, plain);
	ComputeSpriteCorners(ahead, false, false, 180.f, 0.f, 0.f, nullptr, 1.2f, camera, faced);
	for (int k = 0; k < 4; k++) for (int a = 0; a < 3; a++) EXPECT_NEAR(faced[k][a], plain[k][a], 1e-3f);

	const SpriteEdges side = ComputeSpriteEdges(100.f, 100.f, 0.f, r, false, 0.f, 1.f);
	ComputeSpriteCorners(side, false, false, 180.f, 0.f, 0.f, nullptr, 1.2f, camera, faced);
	float mx, mz, my;
	Middle(faced, mx, mz, my);
	EXPECT_NEAR(mx, 100.f, 1e-3f); EXPECT_NEAR(my, 100.f, 1e-3f);
	// [Doruk-Aksoy] The width's direction is square to the bearing (1, 1), the right edge ending south-east of the middle, and the heights are untouched by the stretch.
	const float wx = faced[1][0] - faced[0][0], wy = faced[1][2] - faced[0][2];
	EXPECT_NEAR(wx * 1.f + wy * 1.f, 0.f, 1e-3f);
	EXPECT_NEAR(sqrtf(wx * wx + wy * wy), 32.f, 1e-3f);
	EXPECT_NEAR(faced[1][0] - mx, plain[1][0] > plain[0][0] ? 16.f / sqrtf(2.f) : -16.f / sqrtf(2.f), 1e-3f);
	for (int k = 0; k < 4; k++) EXPECT_NEAR(faced[k][1], plain[k][1], 1e-3f);
}

// [Doruk-Aksoy] Facing the camera and XY-billboarded, the tilt turns about the faced width, so the top edge stays level and the quad leans along the camera's bearing.
TEST(SpriteQuad, AFaceCameraXYBillboardTiltsAlongTheCamerasBearing)
{
	const SpriteRect r = { -16.f, 56.f, 32.f, 56.f };
	const float camera[2] = { 0.f, 0.f };
	const SpriteEdges side = ComputeSpriteEdges(100.f, 100.f, 0.f, r, false, 0.f, 1.f);
	float c[4][3];
	ComputeSpriteCorners(side, true, false, 180.f, 30.f, 0.f, nullptr, 1.f, camera, c);
	EXPECT_NEAR(c[0][1], c[1][1], 1e-3f);
	const float lx = c[0][0] - c[2][0], ly = c[0][2] - c[2][2];
	EXPECT_GT(fabsf(lx), 1.f);
	EXPECT_NEAR(lx, ly, 1e-3f);
}

// [Doruk-Aksoy] Facing north (yaw 180 here), +X shifts east and +Y shifts down, each flag reversing its own axis.
TEST(SpriteQuad, ASpriteOffsetShiftsRightAndDownUnlessFlipped)
{
	float s[3];
	ComputeSpriteOffsetShift(10.f, 0.f, false, false, 180.f, 0.f, false, 1.2f, s);
	EXPECT_NEAR(s[0], 10.f, 1e-4f); EXPECT_NEAR(s[1], 0.f, 1e-4f); EXPECT_NEAR(s[2], 0.f, 1e-4f);
	ComputeSpriteOffsetShift(0.f, 10.f, false, false, 180.f, 30.f, false, 1.2f, s);
	EXPECT_NEAR(s[0], 0.f, 1e-4f); EXPECT_NEAR(s[1], -10.f, 1e-4f); EXPECT_NEAR(s[2], 0.f, 1e-4f);
	ComputeSpriteOffsetShift(10.f, 10.f, true, true, 180.f, 0.f, false, 1.f, s);
	EXPECT_NEAR(s[0], -10.f, 1e-4f); EXPECT_NEAR(s[1], 10.f, 1e-4f);
}

// [Doruk-Aksoy] Pitched, the down shift follows the view's tilted up and its height is unstretched; looking straight down it runs along the ground.
TEST(SpriteQuad, APitchedSpriteOffsetFollowsTheViewsUp)
{
	float s[3];
	ComputeSpriteOffsetShift(0.f, 12.f, false, false, 180.f, 0.f, true, 1.2f, s);
	EXPECT_NEAR(s[1], -10.f, 1e-4f);
	ComputeSpriteOffsetShift(0.f, 10.f, false, false, 180.f, 90.f, true, 1.f, s);
	EXPECT_NEAR(s[0], 0.f, 1e-4f); EXPECT_NEAR(s[1], 0.f, 1e-4f); EXPECT_NEAR(s[2], -10.f, 1e-4f);
}

// [Doruk-Aksoy] Each corner within a thousandth of where UZDoom's matrix puts it.
static void ExpectCorner(const float c[3], float x, float h, float y)
{
	EXPECT_NEAR(c[0], x, 1e-3f); EXPECT_NEAR(c[1], h, 1e-3f); EXPECT_NEAR(c[2], y, 1e-3f);
}

TEST(SpriteQuad, AFlatSpriteLiesAtItsHeightWithItsTopTheWayItFaces)
{
	// [Doruk-Aksoy] A 32 by 32 frame centred on its origin, facing east, then north.
	const SpriteRect r = { -16.f, -16.f, 32.f, 32.f };
	float c[4][3];
	ComputeFlatSpriteCorners(100.f, 200.f, 10.f, r, 0.f, 0.f, 0.f, false, c);
	ExpectCorner(c[0], 116.f, 10.f, 216.f);
	ExpectCorner(c[1], 116.f, 10.f, 184.f);
	ExpectCorner(c[2], 84.f, 10.f, 216.f);
	ExpectCorner(c[3], 84.f, 10.f, 184.f);
	ComputeFlatSpriteCorners(100.f, 200.f, 10.f, r, 90.f, 0.f, 0.f, false, c);
	ExpectCorner(c[0], 84.f, 10.f, 216.f);
	ExpectCorner(c[1], 116.f, 10.f, 216.f);
}

TEST(SpriteQuad, AFlatSpriteTiltsByItsPitchHeldWithinAHalfTurn)
{
	const SpriteRect r = { -16.f, -16.f, 32.f, 32.f };
	float c[4][3];
	ComputeFlatSpriteCorners(100.f, 200.f, 10.f, r, 0.f, 90.f, 0.f, false, c);
	ExpectCorner(c[0], 100.f, -6.f, 216.f);
	ExpectCorner(c[2], 100.f, 26.f, 216.f);
	float wrapped[4][3], plain[4][3];
	ComputeFlatSpriteCorners(100.f, 200.f, 10.f, r, 0.f, 350.f, 0.f, false, wrapped);
	ComputeFlatSpriteCorners(100.f, 200.f, 10.f, r, 0.f, -10.f, 0.f, false, plain);
	for (int k = 0; k < 4; k++) ExpectCorner(wrapped[k], plain[k][0], plain[k][1], plain[k][2]);
}

TEST(SpriteQuad, AFlatSpriteRollsAboutItsOriginUnlessAboutTheMiddle)
{
	// [Doruk-Aksoy] A frame hung off its origin, so the two pivots part.
	const SpriteRect r = { 0.f, 0.f, 32.f, 32.f };
	float c[4][3];
	ComputeFlatSpriteCorners(100.f, 200.f, 10.f, r, 0.f, 0.f, 0.f, false, c);
	ExpectCorner(c[3], 68.f, 10.f, 168.f);
	ComputeFlatSpriteCorners(100.f, 200.f, 10.f, r, 0.f, 0.f, 90.f, false, c);
	ExpectCorner(c[3], 132.f, 10.f, 168.f);
	ComputeFlatSpriteCorners(100.f, 200.f, 10.f, r, 0.f, 0.f, 90.f, true, c);
	ExpectCorner(c[3], 100.f, 10.f, 168.f);
}

// [Doruk-Aksoy] uzdoom@95b264bdb6: an isometric sprite stands its radius times the square root of two nearer the viewer, its height and width kept.
TEST(SpriteQuad, AnIsometricSpriteIsDrawnNearerTheViewer)
{
	SpriteEdges e = { -8.f, 100.f, 8.f, 100.f, 56.f, 0.f };
	ComputeIsometricPullIn(20.f, 0.f, 1.f, e);
	EXPECT_FLOAT_EQ(-8.f, e.x1); EXPECT_FLOAT_EQ(8.f, e.x2);
	EXPECT_NEAR(100.f - 20.f * sqrtf(2.f), e.y1, 1e-4f); EXPECT_NEAR(e.y1, e.y2, 1e-6f);
	EXPECT_FLOAT_EQ(56.f, e.z1); EXPECT_FLOAT_EQ(0.f, e.z2);
	SpriteEdges side = { 0.f, -8.f, 0.f, 8.f, 1.f, 0.f };
	ComputeIsometricPullIn(10.f, -1.f, 0.f, side);
	EXPECT_NEAR(10.f * sqrtf(2.f), side.x1, 1e-4f); EXPECT_FLOAT_EQ(-8.f, side.y1); EXPECT_FLOAT_EQ(8.f, side.y2);
}

// [Doruk-Aksoy] uzdoom@95b264bdb6: looking level along an axis, a 16-radius sprite 32 wide and 64 tall stands sqrt(1 + s^2) taller, s its floor distance over its height.
TEST(SpriteQuad, AnIsometricSpriteIsStretchedByItsFloorDistance)
{
	const double s = 16.0 * (sqrt(2.0) + 1.0) / 64.0;
	EXPECT_NEAR(sqrt(1.0 + s * s), ComputeIsometricScaleY(16.f, 32.f, 64.f, 1.f, 0.f, 0.f, 1.f), 1e-5);
	// [Doruk-Aksoy] Along a diagonal the floor distance takes the larger factor and loses half the width times one.
	const float d = sqrtf(0.5f);
	const double sd = (16.0 * (sqrt(2.0) + 1.0 / d) - 16.0) / 64.0;
	EXPECT_NEAR(sqrt(1.0 + sd * sd), ComputeIsometricScaleY(16.f, 32.f, 64.f, d, d, 0.f, 1.f), 1e-5);
	// [Doruk-Aksoy] Looking down 30 degrees takes the pitch out of the stretch and divides by its cosine.
	const double down = sqrt(1.0 + s * s - 2.0 * 0.5 * s) / cos(3.14159265358979 / 6.0);
	EXPECT_NEAR(down, ComputeIsometricScaleY(16.f, 32.f, 64.f, 1.f, 0.f, 0.5f, (float)cos(3.14159265358979 / 6.0)), 1e-4);
}

// [Doruk-Aksoy] No radius, no height, or a floor distance of nothing leaves the sprite as it is.
TEST(SpriteQuad, AnIsometricSpriteWithNothingToStretchKeepsItsHeight)
{
	EXPECT_FLOAT_EQ(1.f, ComputeIsometricScaleY(0.f, 32.f, 64.f, 1.f, 0.f, 0.f, 1.f));
	EXPECT_FLOAT_EQ(1.f, ComputeIsometricScaleY(16.f, 32.f, 0.f, 1.f, 0.f, 0.f, 1.f));
	EXPECT_FLOAT_EQ(1.f, ComputeIsometricScaleY(1.f, 2.f * (float)(sqrt(2.0) + 1.0), 64.f, 1.f, 1.f, 0.f, 1.f));
	// [Doruk-Aksoy] Looking straight down the cosine it divides by is held at 0.01.
	const double s = 16.0 * (sqrt(2.0) + 1.0) / 64.0;
	EXPECT_NEAR(sqrt(1.0 + s * s) / 0.01, ComputeIsometricScaleY(16.f, 32.f, 64.f, 1.f, 0.f, 0.f, 0.f), 1e-2);
}
