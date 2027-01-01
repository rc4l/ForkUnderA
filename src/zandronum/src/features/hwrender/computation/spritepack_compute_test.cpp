// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>

#include <cmath>
#include <cstring>
#include <functional>
#include <utility>
#include <vector>

#include "features/hwrender/computation/spritepack_compute.h"

using namespace zx::hwrender;

namespace {

// [rc4l] A monster as the Complex Doom fight's frame held one: lit from bytes, black-fogged, CPU-lit and half see-through.
ScenePieceData Monster()
{
	ScenePieceData pd = ScenePieceData();
	pd.r = 160 / 255.f; pd.g = 144 / 255.f; pd.b = 128 / 255.f; pd.softLight = -1.f;
	pd.fogDensity = -0.000225f; pd.alpha = 0.5f; pd.fogMode = 1.f; pd.matSlot = 2260.f;
	pd.warpSpeed = 1.f;
	pd.actorR = 0.1234567f; pd.actorG = 0.25f; pd.actorB = 0.f; pd.cpuLight = 1.f;
	pd.brightSlot = 2122.f;
	pd.texFlags = 2.f;
	return pd;
}

// [rc4l] Its billboard, corners in kQuadOrder's order: top two, then bottom two.
void Quad(SpriteCorner c[4])
{
	c[0] = { 2231.761f, -4075.f, 2423.833f, 1.f, 0.f };
	c[1] = { 2228.421f, -4075.f, 2392.159f, 0.f, 0.f };
	c[2] = { 2231.761f, -4096.75f, 2423.833f, 1.f, 1.f };
	c[3] = { 2228.421f, -4096.75f, 2392.159f, 0.f, 1.f };
}

// [rc4l] Packs and unpacks every corner, expecting the record and corners back bit for bit.
void ExpectRoundTrip(const ScenePieceData &pd, const SpriteCorner c[4])
{
	unsigned words[kSpriteWords];
	ASSERT_TRUE(ComputeSpritePack(pd, c, words));
	for (int k = 0; k < 4; k++)
	{
		ScenePieceData back;
		SpriteCorner corner;
		ComputeSpriteUnpack(words, k, back, corner);
		EXPECT_EQ(0, std::memcmp(&back, &pd, sizeof(pd))) << "corner " << k;
		EXPECT_EQ(0, std::memcmp(&corner, &c[k], sizeof(corner))) << "corner " << k;
	}
}

// [rc4l] Whether the monster still packs once edit has changed it.
bool PacksAfter(const std::function<void(ScenePieceData &)> &edit)
{
	ScenePieceData pd = Monster();
	edit(pd);
	SpriteCorner c[4];
	Quad(c);
	unsigned words[kSpriteWords];
	return ComputeSpritePack(pd, c, words);
}

}

TEST(ComputeSpritePack, AMonsterComesBackBitForBit)
{
	SpriteCorner c[4];
	Quad(c);
	ExpectRoundTrip(Monster(), c);
}

TEST(ComputeSpritePack, MirroredAndCollapsedTextureCoordinatesComeBack)
{
	SpriteCorner c[4];
	Quad(c);
	// [rc4l] A rotation drawn mirrored swaps u across the quad.
	for (SpriteCorner &k : c) k.u = 1.f - k.u;
	ExpectRoundTrip(Monster(), c);
	// [rc4l] A sliver whose two edges share one u.
	for (SpriteCorner &k : c) k.u = 0.5f;
	ExpectRoundTrip(Monster(), c);
	// [rc4l] Coloured fog's negative fog mode, a coloured fade and no CPU light.
	ScenePieceData pd = Monster();
	pd.fogMode = -2.f; pd.fogR = 1.f; pd.fogG = 32 / 255.f; pd.fogB = 0.f; pd.cpuLight = 0.f; pd.desaturation = 0.75f;
	ExpectRoundTrip(pd, c);
}

TEST(ComputeSpritePack, AnythingThePackedFormCannotCarryStaysWhole)
{
	EXPECT_TRUE(PacksAfter([](ScenePieceData &) {}));
	EXPECT_FALSE(PacksAfter([](ScenePieceData &p) { p.warpStyle = 1.f; }));
	EXPECT_FALSE(PacksAfter([](ScenePieceData &p) { p.warpSpeed = 2.f; }));
	EXPECT_FALSE(PacksAfter([](ScenePieceData &p) { p.nz = 1.f; }));
	EXPECT_FALSE(PacksAfter([](ScenePieceData &p) { p.flood = 1.f; }));
	EXPECT_FALSE(PacksAfter([](ScenePieceData &p) { p.stackId = 3.f; }));
	EXPECT_FALSE(PacksAfter([](ScenePieceData &p) { p.animates = 1.f; }));
	EXPECT_FALSE(PacksAfter([](ScenePieceData &p) { p.plain = 1.f; }));
	EXPECT_FALSE(PacksAfter([](ScenePieceData &p) { p.scrollV = 0.5f; }));
	EXPECT_FALSE(PacksAfter([](ScenePieceData &p) { p.glowTop[3] = 64.f; }));
	EXPECT_FALSE(PacksAfter([](ScenePieceData &p) { p.glowBottom[0] = 1.f; }));
	EXPECT_FALSE(PacksAfter([](ScenePieceData &p) { p.glowTopPlane[1] = 1.f; }));
	EXPECT_FALSE(PacksAfter([](ScenePieceData &p) { p.glowBottomPlane[2] = 1.f; }));
	EXPECT_FALSE(PacksAfter([](ScenePieceData &p) { p.tint[3] = 0.5f; }));
	EXPECT_FALSE(PacksAfter([](ScenePieceData &p) { p.tintRange[0] = 1.f; }));
	// [rc4l] A colour a thing's tint multiplied off the 8-bit steps, or out of range.
	EXPECT_FALSE(PacksAfter([](ScenePieceData &p) { p.r = (160 / 255.f) * (200 / 255.f); }));
	EXPECT_FALSE(PacksAfter([](ScenePieceData &p) { p.g = 1.5f; }));
	EXPECT_FALSE(PacksAfter([](ScenePieceData &p) { p.b = -0.25f; }));
	EXPECT_FALSE(PacksAfter([](ScenePieceData &p) { p.fogG = 0.3f; }));
	EXPECT_FALSE(PacksAfter([](ScenePieceData &p) { p.fogMode = 0.5f; }));
	EXPECT_FALSE(PacksAfter([](ScenePieceData &p) { p.fogMode = 200.f; }));
	EXPECT_FALSE(PacksAfter([](ScenePieceData &p) { p.matSlot = 70000.f; }));
	EXPECT_FALSE(PacksAfter([](ScenePieceData &p) { p.brightSlot = -1.f; }));
	EXPECT_FALSE(PacksAfter([](ScenePieceData &p) { p.texFlags = 65536.f; }));
	EXPECT_FALSE(PacksAfter([](ScenePieceData &p) { p.cpuLight = 0.5f; }));
}

TEST(ComputeSpritePack, TextureCoordinatesThatAreNoRectangleStayWhole)
{
	ScenePieceData pd = Monster();
	SpriteCorner c[4];
	unsigned words[kSpriteWords];
	Quad(c);
	c[3].u = 0.5f;
	EXPECT_FALSE(ComputeSpritePack(pd, c, words));
	Quad(c);
	c[2].v = 0.25f;
	EXPECT_FALSE(ComputeSpritePack(pd, c, words));
}

TEST(ComputeSpriteRef, TheTopBitTellsACornerFromAVertex)
{
	EXPECT_EQ(0x8000001fu, ComputeSpriteRef(28, 3));
	EXPECT_EQ(0x80000000u, ComputeSpriteRef(0, 0));
	EXPECT_EQ(5u, ComputeGeneralRef(5));
	EXPECT_EQ(0x7fffffffu, ComputeGeneralRef(0xffffffffu));
}

namespace {

// [Doruk-Aksoy] A 32-wide, 56-tall quad facing a view down +y (perpendicular +x), standing at (100, 0, 200) in scene x, height, map y.
void TicQuad(SpriteCorner c[4])
{
	c[0] = { 84.f, 56.f, 200.f, 0.f, 0.f };
	c[1] = { 116.f, 56.f, 200.f, 1.f, 0.f };
	c[2] = { 84.f, 0.f, 200.f, 0.f, 1.f };
	c[3] = { 116.f, 0.f, 200.f, 1.f, 1.f };
}

SpriteMotion Moving(bool xy, bool face = false) { return SpriteMotion{ 100.f, 200.f, 1.f, 0.f, 8.f, 4.f, -16.f, xy, face }; }

} // namespace

TEST(SpriteMotionCorners, AtTheTicsEndFromTheTicsViewTheyStandAsStored)
{
	SpriteCorner in[4], out[4];
	TicQuad(in);
	ComputeSpriteMotionCorners(in, Moving(false), ComputeSpriteFrameView(1.f, 1.f, 0.f, 30.f, 1.f, 0.f, 0.f), out);
	for (int k = 0; k < 4; k++)
	{
		EXPECT_FLOAT_EQ(in[k].x, out[k].x);
		EXPECT_FLOAT_EQ(in[k].y, out[k].y);
		EXPECT_FLOAT_EQ(in[k].z, out[k].z);
		EXPECT_EQ(in[k].u, out[k].u);
		EXPECT_EQ(in[k].v, out[k].v);
	}
}

TEST(SpriteMotionCorners, AtTheTicsStartTheWholeMoveIsTakenBack)
{
	SpriteCorner in[4], out[4];
	TicQuad(in);
	ComputeSpriteMotionCorners(in, Moving(false), ComputeSpriteFrameView(0.f, 1.f, 0.f, 0.f, 1.f, 0.f, 0.f), out);
	EXPECT_FLOAT_EQ(76.f, out[0].x);
	EXPECT_FLOAT_EQ(52.f, out[0].y);
	EXPECT_FLOAT_EQ(216.f, out[0].z);
	EXPECT_FLOAT_EQ(108.f, out[3].x);
	EXPECT_FLOAT_EQ(-4.f, out[3].y);
	// [Doruk-Aksoy] Half way, half of it.
	ComputeSpriteMotionCorners(in, Moving(false), ComputeSpriteFrameView(0.5f, 1.f, 0.f, 0.f, 1.f, 0.f, 0.f), out);
	EXPECT_FLOAT_EQ(80.f, out[0].x);
	EXPECT_FLOAT_EQ(208.f, out[0].z);
}

TEST(SpriteMotionCorners, AViewTurnedAQuarterTurnsTheQuadAboutItsCentre)
{
	SpriteCorner in[4], out[4];
	TicQuad(in);
	// [Doruk-Aksoy] The view now looks down -x, so the perpendicular is +y on the map (scene z).
	ComputeSpriteMotionCorners(in, Moving(false), ComputeSpriteFrameView(1.f, 0.f, 1.f, 0.f, 1.f, 0.f, 0.f), out);
	EXPECT_FLOAT_EQ(100.f, out[0].x);
	EXPECT_FLOAT_EQ(184.f, out[0].z);
	EXPECT_FLOAT_EQ(100.f, out[1].x);
	EXPECT_FLOAT_EQ(216.f, out[1].z);
	EXPECT_FLOAT_EQ(56.f, out[1].y);
}

TEST(SpriteMotionCorners, AnXYBillboardLeansBackByThePitchAboutItsMiddle)
{
	SpriteCorner in[4], out[4];
	TicQuad(in);
	// [Doruk-Aksoy] Level, nothing turns.
	ComputeSpriteMotionCorners(in, Moving(true), ComputeSpriteFrameView(1.f, 1.f, 0.f, 0.f, 1.f, 0.f, 0.f), out);
	for (int k = 0; k < 4; k++) { EXPECT_NEAR(in[k].x, out[k].x, 1e-4f); EXPECT_NEAR(in[k].y, out[k].y, 1e-4f); EXPECT_NEAR(in[k].z, out[k].z, 1e-4f); }
	// [Doruk-Aksoy] Pitched 90 degrees the quad lies flat: its top edge swings onto the map about the middle (100, 28, 200), keeping its x.
	ComputeSpriteMotionCorners(in, Moving(true), ComputeSpriteFrameView(1.f, 1.f, 0.f, 90.f, 1.f, 0.f, 0.f), out);
	EXPECT_NEAR(84.f, out[0].x, 1e-4f);
	EXPECT_NEAR(28.f, out[0].y, 1e-4f);
	EXPECT_NEAR(172.f, out[0].z, 1e-4f);
	EXPECT_NEAR(28.f, out[2].y, 1e-4f);
	EXPECT_NEAR(228.f, out[2].z, 1e-4f);
	// [Doruk-Aksoy] uzdoom@111fd483: with the pixel stretch undone for the turn, the 28 units above the middle lie 28 * 1.2 across.
	ComputeSpriteMotionCorners(in, Moving(true), ComputeSpriteFrameView(1.f, 1.f, 0.f, 90.f, 1.2f, 0.f, 0.f), out);
	EXPECT_NEAR(28.f, out[0].y, 1e-4f);
	EXPECT_NEAR(200.f - 28.f * 1.2f, out[0].z, 1e-4f);
	EXPECT_NEAR(200.f + 28.f * 1.2f, out[2].z, 1e-4f);
}

// [Doruk-Aksoy] Word 27 tells the shader a sprite moves (1), tilts as an XY billboard (2) and faces the camera (4); a still one holds none.
TEST(SpriteMotionCorners, TheMotionWordCarriesTheXYAndFaceCameraBits)
{
	SpriteCorner c[4];
	Quad(c);
	unsigned words[kSpriteWords];
	const struct { bool moving, xy, face; unsigned want; } cases[] = {
		{ false, false, false, 0u }, { true, false, false, 1u }, { true, true, false, 3u }, { true, false, true, 5u }, { true, true, true, 7u } };
	for (const auto &k : cases)
	{
		const SpriteMotion m = Moving(k.xy, k.face);
		ASSERT_TRUE(ComputeSpritePack(Monster(), c, words, k.moving ? &m : nullptr));
		EXPECT_EQ(k.want, words[27]);
	}
}

TEST(SpriteMotionCorners, AFramesViewTakesTheCosineAndSineOfMinusThePitch)
{
	const float pitch = 23.5f, ang = -pitch * 3.14159265358979323846f / 180.f;
	const SpriteFrameView v = ComputeSpriteFrameView(0.25f, 0.6f, 0.8f, pitch, 1.2f, 3.f, 4.f);
	EXPECT_EQ(v.cs, std::cos(ang)); EXPECT_EQ(v.sn, std::sin(ang));
	EXPECT_EQ(v.frac, 0.25f); EXPECT_EQ(v.perpX, 0.6f); EXPECT_EQ(v.perpY, 0.8f); EXPECT_EQ(v.stretch, 1.2f); EXPECT_EQ(v.camX, 3.f); EXPECT_EQ(v.camY, 4.f);
}

// [Doruk-Aksoy] uzdoom@b3207871: a face-camera sprite's width turns about its middle square to the bearing from the camera, which a sprite dead ahead already is.
TEST(SpriteMotionCorners, AFaceCameraSpriteTurnsItsWidthSquareToTheCamerasBearing)
{
	SpriteCorner in[4], out[4], plain[4];
	TicQuad(in);
	// [Doruk-Aksoy] The perpendicular +x is a view down -y (perp = (-dirY, dirX)): seen from (100, 400) the quad's middle is dead ahead, the same as without.
	ComputeSpriteMotionCorners(in, Moving(false, true), ComputeSpriteFrameView(1.f, 1.f, 0.f, 0.f, 1.f, 100.f, 400.f), out);
	ComputeSpriteMotionCorners(in, Moving(false), ComputeSpriteFrameView(1.f, 1.f, 0.f, 0.f, 1.f, 100.f, 400.f), plain);
	for (int k = 0; k < 4; k++) { EXPECT_NEAR(plain[k].x, out[k].x, 1e-4f); EXPECT_NEAR(plain[k].z, out[k].z, 1e-4f); }
	// [Doruk-Aksoy] From (-100, 400) the bearing is (1, -1): the width runs along (1, 1) about the middle (100, 200), its heights kept.
	ComputeSpriteMotionCorners(in, Moving(false, true), ComputeSpriteFrameView(1.f, 1.f, 0.f, 0.f, 1.f, -100.f, 400.f), out);
	const float h = 16.f / std::sqrt(2.f);
	EXPECT_NEAR(100.f - h, out[0].x, 1e-3f); EXPECT_NEAR(200.f - h, out[0].z, 1e-3f);
	EXPECT_NEAR(100.f + h, out[1].x, 1e-3f); EXPECT_NEAR(200.f + h, out[1].z, 1e-3f);
	EXPECT_FLOAT_EQ(56.f, out[0].y);
	// [Doruk-Aksoy] Slid half back, the bearing is taken from where the middle is drawn, (96, 208) from (96, 408): straight ahead again.
	ComputeSpriteMotionCorners(in, Moving(false, true), ComputeSpriteFrameView(0.5f, 1.f, 0.f, 0.f, 1.f, 96.f, 408.f), out);
	EXPECT_NEAR(80.f, out[0].x, 1e-3f); EXPECT_NEAR(208.f, out[0].z, 1e-3f);
	// [Doruk-Aksoy] A camera on the middle takes the bearing (1, 0), as UZDoom's atan2(0, 0) does: the width along +y.
	ComputeSpriteMotionCorners(in, Moving(false, true), ComputeSpriteFrameView(1.f, 1.f, 0.f, 0.f, 1.f, 100.f, 200.f), out);
	EXPECT_NEAR(100.f, out[0].x, 1e-3f); EXPECT_NEAR(184.f, out[0].z, 1e-3f);
}

// [Doruk-Aksoy] Facing the camera and XY-billboarded, the tilt turns about the faced width: the top edge stays level and leans along the bearing.
TEST(SpriteMotionCorners, AFaceCameraXYBillboardTiltsAlongTheBearing)
{
	SpriteCorner in[4], out[4];
	TicQuad(in);
	ComputeSpriteMotionCorners(in, Moving(true, true), ComputeSpriteFrameView(1.f, 1.f, 0.f, 30.f, 1.f, 0.f, 100.f), out);
	EXPECT_NEAR(out[0].y, out[1].y, 1e-3f);
	const float lx = out[0].x - out[2].x, lz = out[0].z - out[2].z;
	EXPECT_GT(std::fabs(lx), 1.f);
	EXPECT_NEAR(lx, lz, 1e-3f);
}

// [Doruk-Aksoy] The player's pass draws every run; a camera's pass only the runs behind the tic stream's.
TEST(PassDrawsRun, ACameraPassLeavesOutTheTicStream)
{
	EXPECT_TRUE(ComputePassDrawsRun(0, 3, false));
	EXPECT_TRUE(ComputePassDrawsRun(2, 3, false));
	EXPECT_FALSE(ComputePassDrawsRun(0, 3, true));
	EXPECT_FALSE(ComputePassDrawsRun(2, 3, true));
	EXPECT_TRUE(ComputePassDrawsRun(3, 3, true));
	EXPECT_TRUE(ComputePassDrawsRun(0, 0, true));
}

// [Doruk-Aksoy] A bindless table, or the atlas and per-material bindings of OpenGL and Direct3D 11, carry a tic stream; WebGPU without bindless keeps the CPU path.
TEST(TicSpritesSupported, BindlessOrBindingEachMaterial)
{
	EXPECT_TRUE(ComputeTicSpritesSupported(true, false));
	EXPECT_TRUE(ComputeTicSpritesSupported(false, true));
	EXPECT_TRUE(ComputeTicSpritesSupported(true, true));
	EXPECT_FALSE(ComputeTicSpritesSupported(false, false));
}

// [Doruk-Aksoy] A reset atlas or one switched on or off makes the packed tic sprites' page coordinates stale.
TEST(TicAtlasChanged, ResetOrSwitched)
{
	EXPECT_FALSE(ComputeTicAtlasChanged(3, true, 3, true));
	EXPECT_FALSE(ComputeTicAtlasChanged(3, false, 3, false));
	EXPECT_TRUE(ComputeTicAtlasChanged(3, true, 4, true));
	EXPECT_TRUE(ComputeTicAtlasChanged(3, true, 3, false));
	EXPECT_TRUE(ComputeTicAtlasChanged(3, false, 3, true));
}

TEST(SpritePack, ClosedPlacesSkipThoseThatDidNotPack)
{
	const char packed[] = { 1, 0, 1, 1, 0 };
	int place[5];
	EXPECT_EQ(3, ComputeClosedPlaces(packed, 5, place));
	const int want[] = { 0, -1, 1, 2, -1 };
	for (int k = 0; k < 5; k++) EXPECT_EQ(want[k], place[k]);
	EXPECT_EQ(0, ComputeClosedPlaces(packed, 0, place));
}

// [Doruk-Aksoy] An upright quad's line runs from its left edge to its right, and one that leans to either side or back has none.
TEST(SpriteLine, AnUprightQuadStandsOnOne)
{
	SpriteCorner c[4];
	TicQuad(c);
	float ex = -1.f, ey = -1.f;
	ComputeSpriteLine(c, ex, ey);
	EXPECT_FLOAT_EQ(0.5f * (c[1].x - c[0].x), ex);
	EXPECT_FLOAT_EQ(0.5f * (c[1].z - c[0].z), ey);
	EXPECT_NE(0.f, ex);
	for (int k = 0; k < 4; k++)
	{
		SpriteCorner lean[4] = { c[0], c[1], c[2], c[3] };
		(k & 1 ? lean[k / 2 + 2].x : lean[k / 2 + 2].z) += 3.f;
		ComputeSpriteLine(lean, ex, ey);
		EXPECT_EQ(0.f, ex);
		EXPECT_EQ(0.f, ey);
	}
}

// [Doruk-Aksoy] A quad cut in two keeps its outer edges bit for bit and shares the cut's.
TEST(SpritePart, TwoPartsMakeTheWhole)
{
	SpriteCorner c[4], left[4], right[4];
	Quad(c);
	ComputeSpritePart(c, { 0.f, 0.3f }, left);
	ComputeSpritePart(c, { 0.3f, 1.f }, right);
	EXPECT_EQ(0, std::memcmp(&c[0], &left[0], sizeof(c[0])));
	EXPECT_EQ(0, std::memcmp(&c[2], &left[2], sizeof(c[0])));
	EXPECT_EQ(0, std::memcmp(&c[1], &right[1], sizeof(c[0])));
	EXPECT_EQ(0, std::memcmp(&c[3], &right[3], sizeof(c[0])));
	EXPECT_EQ(0, std::memcmp(&left[1], &right[0], sizeof(c[0])));
	EXPECT_EQ(0, std::memcmp(&left[3], &right[2], sizeof(c[0])));
	EXPECT_NEAR(0.7f * c[0].x + 0.3f * c[1].x, left[1].x, 1e-3f);
	EXPECT_NEAR(0.7f, left[1].u, 1e-6f);
}

// [Doruk-Aksoy] Cut at a height, the parts meet there and keep the picture where it was, whichever way up the quad lists its corners.
TEST(SpritePiece, PartsUpAQuadMeetAndKeepItsEdges)
{
	SpriteCorner c[4];
	Quad(c);
	for (const bool flipped : { false, true })
	{
		if (flipped) { std::swap(c[0], c[2]); std::swap(c[1], c[3]); }
		const int foot = c[0].y < c[2].y ? 0 : 2, top = 2 - foot;
		SpriteCorner below[4], above[4];
		ComputeSpritePart(c, { 0.f, 1.f, 0.f, 0.25f }, below);
		ComputeSpritePart(c, { 0.f, 1.f, 0.25f, 1.f }, above);
		for (int k = 0; k < 2; k++)
		{
			EXPECT_EQ(0, std::memcmp(&c[foot + k], &below[foot + k], sizeof(c[0])));
			EXPECT_EQ(0, std::memcmp(&c[top + k], &above[top + k], sizeof(c[0])));
			EXPECT_EQ(0, std::memcmp(&below[top + k], &above[foot + k], sizeof(c[0])));
			EXPECT_NEAR(0.75f * c[foot + k].y + 0.25f * c[top + k].y, below[top + k].y, 1e-3f);
			EXPECT_NEAR(0.75f * c[foot + k].v + 0.25f * c[top + k].v, below[top + k].v, 1e-5f);
		}
	}
}

// [Doruk-Aksoy] A packed sprite's piece is a packed sprite holding the same record, drawn where the whole one is.
TEST(SpritePiece, APackedSpritesPieceHoldsItsRecord)
{
	SpriteCorner c[4], part[4], held;
	Quad(c);
	std::vector<unsigned> words(2 * kSpriteWords, 0u);
	ASSERT_TRUE(ComputeSpritePack(Monster(), c, &words[kSpriteWords]));
	unsigned out[kSpriteWords], refs[6];
	const SpriteFrameView view = ComputeSpriteFrameView(0.5f, 1.f, 0.f, 0.f, 1.f, 0.f, 0.f);
	ComputeSpritePiece(words.data(), ComputeSpriteRef(kSpriteWords, 0), view, { 0.25f, 0.75f }, 720u, out, refs);
	ComputeSpritePart(c, { 0.25f, 0.75f }, part);
	for (int k = 0; k < 4; k++)
	{
		ScenePieceData back;
		const ScenePieceData whole = Monster();
		ComputeSpriteUnpack(out, k, back, held);
		EXPECT_EQ(0, std::memcmp(&back, &whole, sizeof(whole)));
		EXPECT_EQ(0, std::memcmp(&held, &part[k], sizeof(held))) << "corner " << k;
	}
	const int corners[6] = { 0, 1, 2, 2, 1, 3 };
	for (int v = 0; v < 6; v++) EXPECT_EQ(ComputeSpriteRef(720u, corners[v]), refs[v]);
}

// [Doruk-Aksoy] A moving sprite's piece stands still where this view draws that part of it, however it turns.
TEST(SpritePiece, AMovingSpritesPieceIsCutWhereItIsDrawn)
{
	for (const bool xy : { false, true })
		for (const bool face : { false, true })
		{
			SpriteCorner c[4], drawn[4], part[4], held;
			TicQuad(c);
			const SpriteMotion m = Moving(xy, face);
			unsigned words[kSpriteWords], out[kSpriteWords], refs[6];
			ASSERT_TRUE(ComputeSpritePack(Monster(), c, words, &m));
			const SpriteFrameView view = ComputeSpriteFrameView(0.5f, 0.6f, 0.8f, 20.f, 1.2f, -100.f, 400.f);
			ComputeSpritePiece(words, ComputeSpriteRef(0u, 0), view, { 0.f, 0.4f }, 0u, out, refs);
			EXPECT_EQ(0u, out[27]);
			ComputeSpriteMotionCorners(c, m, view, drawn);
			ComputeSpritePart(drawn, { 0.f, 0.4f }, part);
			for (int k = 0; k < 4; k++)
			{
				ScenePieceData back;
				ComputeSpriteUnpack(out, k, back, held);
				EXPECT_EQ(0, std::memcmp(&held, &part[k], sizeof(held))) << "corner " << k;
			}
		}
}

// [Doruk-Aksoy] A quad kept as six vertices gives a piece of six, naming the same record.
TEST(SpritePiece, AGeneralQuadsPieceIsSixVertices)
{
	SpriteCorner c[4], part[4];
	Quad(c);
	const int corners[6] = { 0, 1, 2, 2, 1, 3 };
	std::vector<float> verts(12 * 6, 0.f);
	for (int v = 0; v < 6; v++)
	{
		const SpriteCorner &k = c[corners[v]];
		const float vertex[6] = { k.x, k.y, k.z, k.u, k.v, 77.f };
		std::memcpy(&verts[(6 + v) * 6], vertex, sizeof(vertex));
	}
	std::vector<unsigned> words(verts.size());
	std::memcpy(words.data(), verts.data(), verts.size() * sizeof(float));
	unsigned out[kSpriteWords], refs[6];
	const SpriteFrameView view = ComputeSpriteFrameView(1.f, 1.f, 0.f, 0.f, 1.f, 0.f, 0.f);
	ComputeSpritePiece(words.data(), ComputeGeneralRef(6u), view, { 0.5f, 1.f }, 720u, out, refs);
	ComputeSpritePart(c, { 0.5f, 1.f }, part);
	float made[kSpriteWords];
	std::memcpy(made, out, sizeof(made));
	for (int v = 0; v < 6; v++)
	{
		const SpriteCorner &k = part[corners[v]];
		EXPECT_EQ(k.x, made[v * 6]); EXPECT_EQ(k.y, made[v * 6 + 1]); EXPECT_EQ(k.z, made[v * 6 + 2]);
		EXPECT_EQ(k.u, made[v * 6 + 3]); EXPECT_EQ(k.v, made[v * 6 + 4]); EXPECT_EQ(77.f, made[v * 6 + 5]);
		EXPECT_EQ(ComputeGeneralRef(120u + v), refs[v]);
	}
}
