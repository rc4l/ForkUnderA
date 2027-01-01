// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/hwrender/computation/spriteatlas_compute.h"

#include <gtest/gtest.h>

using namespace zx::hwrender;

TEST(SpriteAtlasCompute, RectanglesFillAShelfThenStartTheNext)
{
	std::vector<AtlasPage> pages;
	AtlasPlace a, b, c;
	ASSERT_TRUE(ComputeAtlasPlace(pages, 2, 100, 100, 60, 30, a));
	ASSERT_TRUE(ComputeAtlasPlace(pages, 2, 100, 100, 40, 20, b));
	ASSERT_TRUE(ComputeAtlasPlace(pages, 2, 100, 100, 50, 30, c));
	EXPECT_EQ(0, a.page); EXPECT_EQ(0, a.x); EXPECT_EQ(0, a.y);
	EXPECT_EQ(0, b.page); EXPECT_EQ(60, b.x); EXPECT_EQ(0, b.y) << "beside the first, on a shelf no more than twice its height";
	EXPECT_EQ(0, c.page); EXPECT_EQ(0, c.x); EXPECT_EQ(30, c.y) << "no room left on the first shelf";
	ASSERT_EQ(1u, pages.size());
	EXPECT_EQ(60, pages[0].top);
}

// [rc4l] A tiny sprite on a tall shelf would waste the shelf's height under it.
TEST(SpriteAtlasCompute, AShortRectangleStartsItsOwnShelf)
{
	std::vector<AtlasPage> pages;
	AtlasPlace a, b;
	ASSERT_TRUE(ComputeAtlasPlace(pages, 1, 100, 100, 10, 50, a));
	ASSERT_TRUE(ComputeAtlasPlace(pages, 1, 100, 100, 10, 10, b));
	EXPECT_EQ(50, b.y);
	EXPECT_EQ(0, b.x);
}

TEST(SpriteAtlasCompute, AFullPageSpillsToTheNextAndTheLastRefuses)
{
	std::vector<AtlasPage> pages;
	AtlasPlace p;
	ASSERT_TRUE(ComputeAtlasPlace(pages, 2, 64, 64, 64, 64, p));
	EXPECT_EQ(0, p.page);
	ASSERT_TRUE(ComputeAtlasPlace(pages, 2, 64, 64, 64, 40, p));
	EXPECT_EQ(1, p.page);
	EXPECT_EQ(0, p.y);
	EXPECT_FALSE(ComputeAtlasPlace(pages, 2, 64, 64, 64, 40, p)) << "both pages full";
	EXPECT_FALSE(ComputeAtlasPlace(pages, 2, 64, 64, 65, 1, p)) << "wider than a page";
	EXPECT_FALSE(ComputeAtlasPlace(pages, 2, 64, 64, 1, 65, p)) << "taller than a page";
	EXPECT_FALSE(ComputeAtlasPlace(pages, 2, 64, 64, 0, 4, p));
	EXPECT_FALSE(ComputeAtlasPlace(pages, 2, 64, 64, 4, 0, p));
}

TEST(SpriteAtlasCompute, CoordinatesLandInTheImagesRectangle)
{
	float u = 0.f, v = 1.f;
	ComputeAtlasUV(100, 200, 50, 40, 1000, 2000, u, v);
	EXPECT_FLOAT_EQ(0.1f, u);
	EXPECT_FLOAT_EQ(0.12f, v);
	u = 1.f; v = 0.5f;
	ComputeAtlasUV(100, 200, 50, 40, 1000, 2000, u, v);
	EXPECT_FLOAT_EQ(0.15f, u);
	EXPECT_FLOAT_EQ(0.11f, v);
}

TEST(SpriteAtlasCompute, ASpanLandsWhereTheImagesOwnRowsDo)
{
	float top = 0.45f, bottom = 1.f, u = 0.f, v = 0.45f, w = 1.f;
	ComputeAtlasSpan(200, 40, 2000, top, bottom);
	ComputeAtlasUV(100, 200, 50, 40, 1000, 2000, u, v);
	ComputeAtlasUV(100, 200, 50, 40, 1000, 2000, u, w);
	EXPECT_FLOAT_EQ(v, top);
	EXPECT_FLOAT_EQ(w, bottom);
}

TEST(SpriteAtlasCompute, OnlyPlainPointSampledSpritesOnThePerMaterialPathDrawFromIt)
{
	const AtlasCandidate yes = { true, true, true, true, 64, 128, true };
	EXPECT_TRUE(ComputeAtlasEligible(yes, 512));
	AtlasCandidate c = yes; c.perMaterial = false;
	EXPECT_FALSE(ComputeAtlasEligible(c, 512)) << "the material array already carries every texture";
	c = yes; c.pointSampled = false;
	EXPECT_FALSE(ComputeAtlasEligible(c, 512)) << "filtering or mipmaps would sample the neighbours";
	c = yes; c.sprite = false;
	EXPECT_FALSE(ComputeAtlasEligible(c, 512));
	c = yes; c.plainTexture = false;
	EXPECT_FALSE(ComputeAtlasEligible(c, 512));
	c = yes; c.width = 513;
	EXPECT_FALSE(ComputeAtlasEligible(c, 512));
	c = yes; c.height = 513;
	EXPECT_FALSE(ComputeAtlasEligible(c, 512));
	c = yes; c.width = 0;
	EXPECT_FALSE(ComputeAtlasEligible(c, 512));
	c = yes; c.height = 0;
	EXPECT_FALSE(ComputeAtlasEligible(c, 512));
	c = yes; c.registered = false;
	EXPECT_FALSE(ComputeAtlasEligible(c, 512)) << "a texture the manager does not hold at its index (a voxel's palette) would share another's key";
}

// [Doruk-Aksoy] Only a plain flat sprite counts, and each fact that makes a piece something else refuses it alone.
TEST(SpriteAtlasCompute, OnlyAPlainFlatSpriteCountsAsOne)
{
	const AtlasPieceFacts yes = { true, false, false, -1, -1, 0 };
	EXPECT_TRUE(ComputeAtlasPieceEligible(yes));
	AtlasPieceFacts f = yes; f.quad = false;
	EXPECT_FALSE(ComputeAtlasPieceEligible(f)) << "a non-quad whose UVs are not known to stay inside";
	f = yes; f.solid = true;
	EXPECT_FALSE(ComputeAtlasPieceEligible(f));
	f = yes; f.hud = true;
	EXPECT_FALSE(ComputeAtlasPieceEligible(f));
	f = yes; f.mirrorView = 0;
	EXPECT_FALSE(ComputeAtlasPieceEligible(f));
	f = yes; f.onMirror = 0;
	EXPECT_FALSE(ComputeAtlasPieceEligible(f));
	f = yes; f.fuzz = 5;
	EXPECT_FALSE(ComputeAtlasPieceEligible(f)) << "fuzz reads the sprite's own coordinates, which a page would change";
}

TEST(SpriteAtlasCompute, AnImageIsFramedInTransparentTexels)
{
	const unsigned char px[2 * 1 * 4] = { 1, 2, 3, 4, 5, 6, 7, 8 };
	std::vector<unsigned char> out;
	ComputeAtlasFramed(px, 2, 1, out);
	ASSERT_EQ(4u * 3u * 4u, out.size());
	for (int i = 0; i < 16; i++) EXPECT_EQ(0, out[i]) << "the top row is border";
	EXPECT_EQ(0, out[16]) << "the left border of the image's row";
	EXPECT_EQ(1, out[20]);
	EXPECT_EQ(8, out[27]);
	EXPECT_EQ(0, out[28]) << "the right border";
	for (int i = 32; i < 48; i++) EXPECT_EQ(0, out[i]) << "the bottom row is border";
}

TEST(SpriteAtlasCompute, BindingEachMaterialDrawsFromOneLargePageAndTheRestFromTwo)
{
	const AtlasLayout gl = ComputeAtlasLayout(true), other = ComputeAtlasLayout(false);
	EXPECT_EQ(4096, gl.pageSize);
	EXPECT_EQ(1, gl.maxPages);
	EXPECT_EQ(2048, other.pageSize);
	EXPECT_EQ(2, other.maxPages);
}

TEST(SpriteAtlasCompute, AnImageIsKeyedByItsTextureCropAndTranslation)
{
	EXPECT_EQ(ComputeAtlasKey(7, 0, false), ComputeAtlasKey(7, 0, false));
	EXPECT_NE(ComputeAtlasKey(7, 0, false), ComputeAtlasKey(7, 3, false));
	EXPECT_NE(ComputeAtlasKey(7, 3, false), ComputeAtlasKey(8, 3, false));
	EXPECT_NE(ComputeAtlasKey(1, 0, false), ComputeAtlasKey(0, 1, false));
	// [Doruk-Aksoy] A sprite's cropped picture is another image than its framed one.
	EXPECT_NE(ComputeAtlasKey(7, 3, false), ComputeAtlasKey(7, 3, true));
	EXPECT_NE(ComputeAtlasKey(7, 3, true), ComputeAtlasKey(8, 3, false));
	EXPECT_EQ(0x0000000E00000003ull, ComputeAtlasKey(7, 3, false));
	EXPECT_EQ(0x0000000F00000003ull, ComputeAtlasKey(7, 3, true));
	EXPECT_EQ(0xFFFFFFFEFFFFFFFFull, ComputeAtlasKey(-1, -1, false));
}

TEST(SpriteAtlasCompute, AMissNamesTheFirstReasonThatHolds)
{
	const AtlasPieceFacts yes = { true, false, false, -1, -1, 0 };
	EXPECT_EQ(kAtlasTakes, ComputeAtlasMissReason(yes));
	AtlasPieceFacts f = yes; f.gpuModel = true; f.quad = false;
	EXPECT_EQ(kAtlasMissModel, ComputeAtlasMissReason(f));
	f = yes; f.quad = false; f.hud = true;
	EXPECT_EQ(kAtlasMissShape, ComputeAtlasMissReason(f));
	f = yes; f.solid = true;
	EXPECT_EQ(kAtlasMissSolid, ComputeAtlasMissReason(f));
	f = yes; f.hud = true;
	EXPECT_EQ(kAtlasMissHud, ComputeAtlasMissReason(f));
	f = yes; f.mirrorView = 2;
	EXPECT_EQ(kAtlasMissMirror, ComputeAtlasMissReason(f));
	f = yes; f.onMirror = 0;
	EXPECT_EQ(kAtlasMissMirror, ComputeAtlasMissReason(f));
	f = yes; f.fuzz = 3;
	EXPECT_EQ(kAtlasMissFuzz, ComputeAtlasMissReason(f));
	f = yes; f.actorMaterial = true;
	EXPECT_EQ(kAtlasMissActorMaterial, ComputeAtlasMissReason(f)) << "a fua_Material reads the sprite's own coordinates and Texture lines, which a page has neither of";
	EXPECT_FALSE(ComputeAtlasPieceEligible(f));
}

TEST(SpriteAtlasCompute, AModelSurfaceWhoseUVsStayInsideDrawsFromThePage)
{
	AtlasPieceFacts model = { false, true, false, -1, -1, 0, true, true };
	EXPECT_EQ(kAtlasTakes, ComputeAtlasMissReason(model));
	AtlasPieceFacts f = model; f.uvInside = false;
	EXPECT_EQ(kAtlasMissModel, ComputeAtlasMissReason(f));
	f = model; f.hud = true;
	EXPECT_EQ(kAtlasMissHud, ComputeAtlasMissReason(f));
	f = model; f.fuzz = 1;
	EXPECT_EQ(kAtlasMissFuzz, ComputeAtlasMissReason(f));
	f = model; f.gpuModel = false;
	EXPECT_EQ(kAtlasMissSolid, ComputeAtlasMissReason(f)) << "a solid non-quad that no shader places stays off the page";
}

TEST(SpriteAtlasCompute, ANonQuadWhoseUVsStayInsideDrawsFromThePage)
{
	const AtlasPieceFacts decal = { false, false, false, -1, -1, 0, false, true };
	EXPECT_EQ(kAtlasTakes, ComputeAtlasMissReason(decal)) << "a decal clipped to its wall";
	AtlasPieceFacts f = decal; f.uvInside = false;
	EXPECT_EQ(kAtlasMissShape, ComputeAtlasMissReason(f));
	f = decal; f.mirrorView = 1;
	EXPECT_EQ(kAtlasMissMirror, ComputeAtlasMissReason(f));
}

TEST(SpriteAtlasCompute, UVsAreInsideOnlyWhenEveryPairIs)
{
	// x, y, z, u, v per vertex, as MeshVertex holds them.
	const float verts[] = { 0, 0, 0, 0.f, 0.f,   5, 5, 5, 1.f, 1.f,   9, 9, 9, 0.5f, 0.25f };
	EXPECT_TRUE(ComputeAtlasUVInside(verts + 3, 3, 5));
	EXPECT_TRUE(ComputeAtlasUVInside(verts + 3, 1, 5));
	const float wrap[] = { 0, 0, 0, 0.f, 0.f,   5, 5, 5, 1.5f, 0.f };
	EXPECT_FALSE(ComputeAtlasUVInside(wrap + 3, 2, 5));
	const float below[] = { 0, 0, 0, 0.5f, -0.01f };
	EXPECT_FALSE(ComputeAtlasUVInside(below + 3, 1, 5));
	EXPECT_FALSE(ComputeAtlasUVInside(nullptr, 3, 5));
	EXPECT_FALSE(ComputeAtlasUVInside(verts + 3, 0, 5));
}

TEST(SpriteAtlasCompute, AModelsRecordWordsMoveItsUVsAsTheSpriteCornersAre)
{
	float words[3];
	ComputeAtlasModelWords(4096, 4095, 17, 512, 3, words);
	EXPECT_EQ(4096.f, words[0]);
	EXPECT_EQ(4095.f * 4096.f + 17.f, words[1]) << "exact in a float";
	EXPECT_EQ(512.f * 4096.f + 3.f, words[2]);
	for (float u : { 0.f, 0.25f, 1.f })
		for (float v : { 0.f, 0.5f, 1.f })
		{
			float mu = u, mv = v, su = u, sv = v;
			ComputeAtlasModelUV(words, mu, mv);
			ComputeAtlasUV(4095, 17, 512, 3, 4096, 4096, su, sv);
			EXPECT_FLOAT_EQ(su, mu);
			EXPECT_FLOAT_EQ(sv, mv);
		}
	ComputeAtlasModelWords(0, 0, 0, 0, 0, words);
	float u = 0.3f, v = 0.7f;
	ComputeAtlasModelUV(words, u, v);
	EXPECT_EQ(0.3f, u) << "no page leaves the UVs as they are";
	EXPECT_EQ(0.7f, v);
}
