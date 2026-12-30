// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>

#include "features/hwrender/computation/skylook_compute.h"

using namespace zx::hwrender;

namespace {

// [rc4l] A level with sky1 10 scrolled to 30 degrees and sky2 20 at 60, and a transfer line 4 whose upper is 40 and lower 41.
SkyLookIn Level()
{
	SkyLookIn in = {};
	in.sky1 = 10; in.sky2 = 20; in.sky1Pos = 30.f; in.sky2Pos = 60.f;
	in.lineTop = 40; in.lineBottom = 41;
	in.lineTopDraws = true; in.lineBottomValid = true; in.lineBottomDraws = true;
	in.lineTopX = 90.f; in.lineTopY = 8.f; in.lineBottomX = 180.f; in.lineBottomY = 16.f;
	in.lineMirrored = true;
	return in;
}

} // namespace

TEST(SkyLook, AnOrdinarySectorShowsSky1AtItsScroll)
{
	const SkyLook s = ComputeSkyLook(Level());
	EXPECT_EQ(10, s.texture); EXPECT_EQ(30.f, s.xOffset); EXPECT_EQ(0.f, s.yOffset);
	EXPECT_FALSE(s.mirrored); EXPECT_EQ(-1, s.secondTexture);
}

// [rc4l] Sky2 for a Sky2 sector, a swapped level and a double sky, whose second layer is sky1 at sky1's scroll.
TEST(SkyLook, Sky2ForASky2SectorASwapAndADoubleSky)
{
	SkyLookIn in = Level();
	in.sectorSky = kSkyFlatFlag;
	EXPECT_EQ(20, ComputeSkyLook(in).texture);
	EXPECT_EQ(60.f, ComputeSkyLook(in).xOffset);
	in = Level();
	in.swapSkies = true;
	EXPECT_EQ(20, ComputeSkyLook(in).texture);
	in = Level();
	in.doubleSky = true;
	const SkyLook d = ComputeSkyLook(in);
	EXPECT_EQ(20, d.texture); EXPECT_EQ(10, d.secondTexture); EXPECT_EQ(30.f, d.secondXOffset);
}

// [rc4l] With sky2 the same as sky1 every one of those shows sky1 at sky1's scroll, and a double sky has no second layer of it.
TEST(SkyLook, TheSameTwoSkiesAreOneAtSky1sScroll)
{
	SkyLookIn in = Level();
	in.sky2 = 10;
	in.doubleSky = true;
	const SkyLook s = ComputeSkyLook(in);
	EXPECT_EQ(10, s.texture); EXPECT_EQ(30.f, s.xOffset); EXPECT_EQ(-1, s.secondTexture);
}

// [rc4l] MBF's transfer: the line's upper, its offsets and its mirroring, or under lightning its lower.
TEST(SkyLook, ATransferLineGivesItsOwnSky)
{
	SkyLookIn in = Level();
	in.sectorSky = kSkyFlatFlag | 5;
	SkyLook s = ComputeSkyLook(in);
	EXPECT_EQ(40, s.texture); EXPECT_EQ(90.f, s.xOffset); EXPECT_EQ(8.f, s.yOffset); EXPECT_TRUE(s.mirrored);
	in.swapSkies = true;
	s = ComputeSkyLook(in);
	EXPECT_EQ(41, s.texture); EXPECT_EQ(180.f, s.xOffset); EXPECT_EQ(16.f, s.yOffset);
	// [rc4l] Lightning keeps the upper when the line has no lower at all.
	in.lineBottomValid = false;
	EXPECT_EQ(40, ComputeSkyLook(in).texture);
}

// [rc4l] A line whose texture does not draw falls back to the level's sky, as GL's goto normalsky does.
TEST(SkyLook, ALineWithANullTextureFallsBackToTheLevelsSky)
{
	SkyLookIn in = Level();
	in.sectorSky = kSkyFlatFlag | 5;
	in.lineTopDraws = false;
	EXPECT_EQ(10, ComputeSkyLook(in).texture);
	in.swapSkies = true;
	in.lineBottomDraws = false;
	EXPECT_EQ(20, ComputeSkyLook(in).texture);
}

// [rc4l] The key round trip: the level's sky, sky2 and line 0 and line 7's skies, and a sector value with no flag is the level's.
TEST(SkyLook, ASectorsSkyRoundTripsThroughItsQuadKey)
{
	EXPECT_EQ(0, ComputeSkyQuadKey(0));
	EXPECT_EQ(0, ComputeSkyQuadKey(5));
	EXPECT_EQ(1, ComputeSkyQuadKey(kSkyFlatFlag));
	EXPECT_EQ(2, ComputeSkyQuadKey(kSkyFlatFlag | 1));
	EXPECT_EQ(8, ComputeSkyQuadKey(kSkyFlatFlag | 7));
	for (int sky : { 0, kSkyFlatFlag, kSkyFlatFlag | 1, kSkyFlatFlag | 7 })
		EXPECT_EQ(sky, ComputeSkyFromQuadKey(ComputeSkyQuadKey(sky)));
	EXPECT_EQ(0, ComputeSkyFromQuadKey(-3));
}

// [rc4l] RenderDome's -180 degree turn plus the scroll, the mirror's negated u, the y offset over the texture height at the dome's v scale, and the layer.
TEST(SkyLook, TheDomeDrawsAtItsScrollMirrorAndRaise)
{
	float c[8];
	SkyDrawIn in;
	in.xOffset = 90.f; in.mirrored = true; in.yOffset = 32.f; in.vscale = 2.f; in.texh = 128; in.secondLayer = true;
	ComputeSkyDrawConstants(in, c);
	EXPECT_FLOAT_EQ(c[0], -3.14159265f * 0.5f);
	EXPECT_EQ(-1.f, c[1]);
	EXPECT_FLOAT_EQ(c[2], 0.5f);
	EXPECT_EQ(1.f, c[3]);
	EXPECT_EQ(1.f, c[4]);
	EXPECT_EQ(0.f, c[5]);
	EXPECT_EQ(0.f, c[6]);
	in = SkyDrawIn();
	in.xOffset = 180.f; in.yOffset = 32.f;
	ComputeSkyDrawConstants(in, c);
	EXPECT_FLOAT_EQ(c[0], 0.f);
	EXPECT_EQ(1.f, c[1]);
	EXPECT_EQ(0.f, c[2]);
	EXPECT_EQ(0.f, c[3]);
}

// [Doruk-Aksoy] A SKYDEFS layer's u scale rides with the mirror's sign, and its v scale and horizon come after the layer.
TEST(SkyLook, ASkyDefsLayerScalesAboutTheHorizon)
{
	float c[8];
	SkyDrawIn in;
	in.mirrored = true; in.uScale = 0.5f; in.vScale = 2.f; in.horizonV = 0.8f;
	ComputeSkyDrawConstants(in, c);
	EXPECT_FLOAT_EQ(-0.5f, c[1]);
	EXPECT_FLOAT_EQ(2.f, c[4]);
	EXPECT_FLOAT_EQ(0.8f, c[5]);
	EXPECT_EQ(0.f, c[6]);
	EXPECT_EQ(0.f, c[7]);
}

// [Doruk-Aksoy] Doom's 128-high sky meets eye level near texel 103 of the dome's v, close to the 100 SKYDEFS calls the default mid.
TEST(SkyLook, TheDomesHorizonSitsWhereItsRowsCrossEyeLevel)
{
	EXPECT_NEAR(103.f / 128.f, ComputeSkyHorizonV(128 / 230.f, -1250.f, 1.f), 0.01f);
	// [Doruk-Aksoy] A dome lifted clear of eye level has its horizon at the texture's foot, and one sunk below it at its head.
	EXPECT_FLOAT_EQ(2.f, ComputeSkyHorizonV(1.f, 5000.f, 2.f));
	EXPECT_FLOAT_EQ(0.f, ComputeSkyHorizonV(1.f, -100000.f, 1.f));
}

// [Doruk-Aksoy] SSNX MAP16's 329-wide sky went around 3.11 times, turned from UZDoom's and with a seam, and a 2048-wide one half a time.
TEST(SkyLook, ASkyGoesAroundTheDomeAWholeNumberOfTimes)
{
	EXPECT_FLOAT_EQ(4.f, ComputeSkyWraps(256));
	EXPECT_FLOAT_EQ(3.f, ComputeSkyWraps(329));
	EXPECT_FLOAT_EQ(1.f, ComputeSkyWraps(1000));
	EXPECT_FLOAT_EQ(1.f, ComputeSkyWraps(1024));
	EXPECT_FLOAT_EQ(1.f, ComputeSkyWraps(2048));
	EXPECT_FLOAT_EQ(1.f, ComputeSkyWraps(0));
}

// [Doruk-Aksoy] A texture's SKYDEFS layer moves and scales the look, and a foreground sky puts its own layer on top.
TEST(SkyLook, ASkyDefsSkyAddsItsLayersToTheLook)
{
	const SkyLook level = { 10, 30.f, 4.f, false, -1, 0.f };
	EXPECT_TRUE(ComputeSameSkyLook(level, ComputeSkyDefLook(level, nullptr, -1, nullptr)));
	const zx::skydefs::SkyLayerDraw bg = { 90.f, 20.f, 0.5f, 2.f }, fg = { 45.f, -10.f, 1.f, 0.25f };
	const SkyLook s = ComputeSkyDefLook(level, &bg, 12, &fg);
	EXPECT_FLOAT_EQ(120.f, s.xOffset);
	EXPECT_FLOAT_EQ(24.f, s.yOffset);
	EXPECT_FLOAT_EQ(0.5f, s.xScale);
	EXPECT_FLOAT_EQ(2.f, s.yScale);
	EXPECT_EQ(12, s.secondTexture);
	EXPECT_FLOAT_EQ(45.f, s.secondXOffset);
	EXPECT_FLOAT_EQ(-6.f, s.secondYOffset);   // [Doruk-Aksoy] the look's own raise of 4, not its background's 24
	EXPECT_FLOAT_EQ(1.f, s.secondXScale);
	EXPECT_FLOAT_EQ(0.25f, s.secondYScale);
	// [Doruk-Aksoy] A foreground with no texture found leaves the look's own second layer.
	EXPECT_EQ(-1, ComputeSkyDefLook(level, &bg, -1, &fg).secondTexture);
	EXPECT_EQ(-1, ComputeSkyDefLook(level, &bg, 12, nullptr).secondTexture);
}

// [Doruk-Aksoy] A sector features/id24-skydefs mapped shows its flat's sky, unscrolled, and keys above every line's sky.
TEST(SkyLook, AMappedFlatShowsItsOwnSky)
{
	SkyLookIn in = Level();
	in.sectorSky = kSkyDefFlag | 2;
	in.flatSky = 77;
	const SkyLook s = ComputeSkyLook(in);
	EXPECT_EQ(77, s.texture);
	EXPECT_FLOAT_EQ(0.f, s.xOffset);
	EXPECT_EQ(-1, s.secondTexture);
	in.flatSky = -1;
	EXPECT_EQ(10, ComputeSkyLook(in).texture);
	EXPECT_EQ(kSkyDefKeyBase + 2, ComputeSkyQuadKey(kSkyDefFlag | 2));
	EXPECT_EQ(kSkyDefFlag | 2, ComputeSkyFromQuadKey(kSkyDefKeyBase + 2));
	EXPECT_EQ(kSkyDefFlag, ComputeSkyFromQuadKey(ComputeSkyQuadKey(kSkyDefFlag)));
}

// [rc4l] A pass's other skies share a picture when they draw alike, the level's own sky takes none, and past the room a sky is drawn as the level's.
TEST(SkyLook, EachOtherSkyGetsOnePictureWhileThereIsRoom)
{
	const SkyLook level = { 10, 0.f, 0.f, false, -1, 0.f }, a = { 11, 0.f, 0.f, false, -1, 0.f }, b = { 12, 0.f, 0.f, false, -1, 0.f };
	SkyLook looks[2];
	int count = 0;
	EXPECT_EQ(-1, ComputeSkyLookPicture(looks, count, 2, level, level));
	EXPECT_EQ(0, ComputeSkyLookPicture(looks, count, 2, a, level));
	EXPECT_EQ(1, ComputeSkyLookPicture(looks, count, 2, b, level));
	EXPECT_EQ(0, ComputeSkyLookPicture(looks, count, 2, a, level));
	const SkyLook c = { 13, 0.f, 0.f, false, -1, 0.f };
	EXPECT_EQ(-1, ComputeSkyLookPicture(looks, count, 2, c, level));
	EXPECT_EQ(2, count);
	EXPECT_EQ(12, looks[1].texture);
}

TEST(SkyLook, TwoSkiesAreTheSameOnlyWhenEverythingDrawnMatches)
{
	const SkyLook a = { 10, 30.f, 0.f, false, -1, 0.f };
	SkyLook b = a;
	EXPECT_TRUE(ComputeSameSkyLook(a, b));
	b.secondXOffset = 5.f;   // [rc4l] no second layer, so its offset does not count
	EXPECT_TRUE(ComputeSameSkyLook(a, b));
	b = a; b.texture = 11; EXPECT_FALSE(ComputeSameSkyLook(a, b));
	b = a; b.xOffset = 31.f; EXPECT_FALSE(ComputeSameSkyLook(a, b));
	b = a; b.yOffset = 1.f; EXPECT_FALSE(ComputeSameSkyLook(a, b));
	b = a; b.mirrored = true; EXPECT_FALSE(ComputeSameSkyLook(a, b));
	b = a; b.secondTexture = 3; EXPECT_FALSE(ComputeSameSkyLook(a, b));
	SkyLook c = a; c.secondTexture = 3; c.secondXOffset = 1.f;
	SkyLook e = c; e.secondXOffset = 2.f;
	EXPECT_FALSE(ComputeSameSkyLook(c, e));
	e.secondXOffset = 1.f;
	EXPECT_TRUE(ComputeSameSkyLook(c, e));
	// [Doruk-Aksoy] A SKYDEFS layer's scales count, the second layer's only when it has one.
	b = a; b.xScale = 2.f; EXPECT_FALSE(ComputeSameSkyLook(a, b));
	b = a; b.yScale = 2.f; EXPECT_FALSE(ComputeSameSkyLook(a, b));
	b = a; b.secondYScale = 2.f; EXPECT_TRUE(ComputeSameSkyLook(a, b));
	e = c; e.secondYOffset = 1.f; EXPECT_FALSE(ComputeSameSkyLook(c, e));
	e = c; e.secondXScale = 2.f; EXPECT_FALSE(ComputeSameSkyLook(c, e));
	e = c; e.secondYScale = 2.f; EXPECT_FALSE(ComputeSameSkyLook(c, e));
}

TEST(SkyLook, ABoxKeepsOnlyItsTextureAndTurnSoATransferOfTheLevelsBoxSharesItsPicture)
{
	// [rc4l] A 271 line mirrors (args[2] 0) and may raise, neither of which a cube draws.
	const SkyLook level = { 10, 0.f, 0.f, false, -1, 0.f };
	const SkyLook line = { 10, 0.f, 8.f, true, 4, 12.f };
	EXPECT_FALSE(ComputeSameSkyLook(level, line));
	const SkyLook box = ComputeSkyBoxLook(line);
	EXPECT_TRUE(ComputeSameSkyLook(ComputeSkyBoxLook(level), box));
	EXPECT_EQ(10, box.texture);
	EXPECT_EQ(-1, box.secondTexture);
	EXPECT_FLOAT_EQ(0.f, box.secondXOffset);
	// [Doruk-Aksoy] Nor does it draw a SKYDEFS layer's scales or second raise.
	SkyLook scaled = line;
	scaled.xScale = 2.f; scaled.yScale = 3.f;
	scaled.secondYOffset = 5.f; scaled.secondXScale = 2.f; scaled.secondYScale = 2.f;
	EXPECT_TRUE(ComputeSameSkyLook(box, ComputeSkyBoxLook(scaled)));
	EXPECT_FLOAT_EQ(1.f, ComputeSkyBoxLook(scaled).secondXScale);
	SkyLook turned = line; turned.xOffset = 90.f;
	EXPECT_FALSE(ComputeSameSkyLook(box, ComputeSkyBoxLook(turned)));
}

TEST(SkyLook, TheBackgroundIsTheSkyMostSurfacesCarryWithTiesToTheLevelsThenTheLowerKey)
{
	EXPECT_EQ(0, ComputeBackgroundSkyKey(nullptr, 0));
	const int transferRoom[] = { 7, 7, 7, 0 };
	EXPECT_EQ(7, ComputeBackgroundSkyKey(transferRoom, 4));
	const int mostlyLevel[] = { 7, 0, 0, 9 };
	EXPECT_EQ(0, ComputeBackgroundSkyKey(mostlyLevel, 4));
	const int tiedWithLevel[] = { 7, 7, 0, 0 };
	EXPECT_EQ(0, ComputeBackgroundSkyKey(tiedWithLevel, 4));
	const int tiedLevelFirst[] = { 0, 0, 7, 7 };
	EXPECT_EQ(0, ComputeBackgroundSkyKey(tiedLevelFirst, 4));
	const int tiedLines[] = { 9, 9, 7, 7 };
	EXPECT_EQ(7, ComputeBackgroundSkyKey(tiedLines, 4));
	const int tiedLinesLowFirst[] = { 7, 7, 9, 9 };
	EXPECT_EQ(7, ComputeBackgroundSkyKey(tiedLinesLowFirst, 4));
}

TEST(SkyLook, KeysPastTheBackgroundTablesRoomAreLeftOutOfTheVote)
{
	// [rc4l] 32 single keys fill the table, so 40 surfaces of key 99 after them never count and the lowest single key wins its tie.
	int keys[72];
	for (int i = 0; i < 32; i++) keys[i] = 100 + i;
	for (int i = 32; i < 72; i++) keys[i] = 99;
	EXPECT_EQ(100, ComputeBackgroundSkyKey(keys, 72));
}

// [rc4l] A level's sky keys start with its own and list each transfer line's and sky2's once, in the order its sectors carry them.
TEST(SkyLook, ALevelsSkyKeysAreItsOwnThenEachOtherOnce)
{
	const int skies[6] = { 0, kSkyFlatFlag | 4, kSkyFlatFlag, kSkyFlatFlag | 4, 0, kSkyFlatFlag | 7 };
	int keys[8];
	ASSERT_EQ(4, ComputeLevelSkyKeys(skies, 6, keys, 8));
	EXPECT_EQ(0, keys[0]); EXPECT_EQ(5, keys[1]); EXPECT_EQ(1, keys[2]); EXPECT_EQ(8, keys[3]);
	EXPECT_EQ(1, ComputeLevelSkyKeys(skies, 0, keys, 8));
	EXPECT_EQ(0, keys[0]);
}

TEST(SkyLook, ALevelsSkyKeysStopAtTheRoom)
{
	const int skies[3] = { kSkyFlatFlag | 4, kSkyFlatFlag | 5, kSkyFlatFlag | 6 };
	int keys[2] = { -1, -1 };
	ASSERT_EQ(2, ComputeLevelSkyKeys(skies, 3, keys, 2));
	EXPECT_EQ(0, keys[0]); EXPECT_EQ(5, keys[1]);
	EXPECT_EQ(0, ComputeLevelSkyKeys(skies, 3, keys, 0));
}

// [rc4l] Every different look but one may need a picture, since the view's background can be any of them, and looks drawn alike share one.
TEST(SkyLook, PicturesAheadAreTheDifferentLooksLessTheBackgroundAtMostTheRoom)
{
	const SkyLook level = { 10, 0.f, 0.f, false, -1, 0.f }, a = { 11, 0.f, 0.f, false, -1, 0.f }, b = { 12, 0.f, 0.f, false, -1, 0.f };
	const SkyLook looks[4] = { level, a, a, b };
	EXPECT_EQ(2, ComputeSkyLookPicturesAhead(looks, 4, 4));
	EXPECT_EQ(1, ComputeSkyLookPicturesAhead(looks, 4, 1));
	EXPECT_EQ(0, ComputeSkyLookPicturesAhead(looks, 1, 4));
	EXPECT_EQ(0, ComputeSkyLookPicturesAhead(looks, 0, 4));
}
