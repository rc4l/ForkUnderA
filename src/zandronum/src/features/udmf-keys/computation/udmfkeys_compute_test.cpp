// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>
#include "features/udmf-keys/computation/udmfkeys_compute.h"

using namespace zx::udmfkeys;

// [Doruk-Aksoy] A fraction scales the class's health, where the loader once read 0.5 as 0 and spawned a corpse.
TEST(UdmfKeysCompute, APositiveHealthFactorScalesTheClassHealth)
{
	const MapThingHealth half = ComputeMapThingHealth(60, 0.5);
	EXPECT_EQ(30, half.health);
	EXPECT_FALSE(half.dies);
	EXPECT_TRUE(half.ownStart);

	EXPECT_EQ(150, ComputeMapThingHealth(60, 2.5).health);
	EXPECT_EQ(33, ComputeMapThingHealth(100, 0.333).health);	// [Doruk-Aksoy] truncated, as UZDoom's int() does
}

// [Doruk-Aksoy] The default factor of 1 keeps the class's health and no start health of its own.
TEST(UdmfKeysCompute, AFactorOfOneLeavesTheClassHealth)
{
	const MapThingHealth same = ComputeMapThingHealth(60, 1.0);
	EXPECT_EQ(60, same.health);
	EXPECT_FALSE(same.dies);
	EXPECT_FALSE(same.ownStart);
}

// [Doruk-Aksoy] A negative factor is the health itself, its fraction dropped.
TEST(UdmfKeysCompute, ANegativeHealthIsTheHealthItself)
{
	const MapThingHealth fixed = ComputeMapThingHealth(60, -500.0);
	EXPECT_EQ(500, fixed.health);
	EXPECT_FALSE(fixed.dies);
	EXPECT_TRUE(fixed.ownStart);

	EXPECT_EQ(50, ComputeMapThingHealth(60, -50.7).health);
}

// [Doruk-Aksoy] A health of 0 places a corpse.
TEST(UdmfKeysCompute, AZeroHealthDies)
{
	const MapThingHealth dead = ComputeMapThingHealth(60, 0.0);
	EXPECT_EQ(0, dead.health);
	EXPECT_TRUE(dead.dies);
	EXPECT_FALSE(dead.ownStart);
}

// [Doruk-Aksoy] Gravity 0 floats the thing, where the loader once cleared NOGRAVITY and let it fall.
TEST(UdmfKeysCompute, GravityPicksAbsoluteScaleOrFloat)
{
	EXPECT_EQ(GravityMode::Absolute, ComputeMapThingGravityMode(-0.25));
	EXPECT_EQ(GravityMode::Scale, ComputeMapThingGravityMode(0.5));
	EXPECT_EQ(GravityMode::Scale, ComputeMapThingGravityMode(1.0));
	EXPECT_EQ(GravityMode::Float, ComputeMapThingGravityMode(0.0));
}

// [Doruk-Aksoy] frictionfactor is held to 0..1.
TEST(UdmfKeysCompute, FrictionIsHeldToZeroThroughOne)
{
	EXPECT_DOUBLE_EQ(0.0, ComputeUdmfFriction(-0.5));
	EXPECT_DOUBLE_EQ(0.0, ComputeUdmfFriction(0.0));
	EXPECT_DOUBLE_EQ(0.97, ComputeUdmfFriction(0.97));
	EXPECT_DOUBLE_EQ(1.0, ComputeUdmfFriction(1.0));
	EXPECT_DOUBLE_EQ(1.0, ComputeUdmfFriction(3.0));
}

// [Doruk-Aksoy] movefactor never drops under 1/2048.
TEST(UdmfKeysCompute, MoveFactorHasAFloor)
{
	EXPECT_DOUBLE_EQ(1 / 2048., ComputeUdmfMoveFactor(0.0));
	EXPECT_DOUBLE_EQ(1 / 2048., ComputeUdmfMoveFactor(-1.0));
	EXPECT_DOUBLE_EQ(1 / 2048., ComputeUdmfMoveFactor(1 / 2048.));
	EXPECT_DOUBLE_EQ(0.03125, ComputeUdmfMoveFactor(0.03125));
}

// [Doruk-Aksoy] Only a cross of a walking line by something in the air, not standing on a thing, is refused.
TEST(UdmfKeysCompute, AWalkingLineRefusesOnlyAnAirborneCross)
{
	EXPECT_TRUE(ComputeWalkingCrossRefused(true, true, true, false));
	EXPECT_FALSE(ComputeWalkingCrossRefused(true, true, true, true));	// [Doruk-Aksoy] standing on a thing counts as the ground
	EXPECT_FALSE(ComputeWalkingCrossRefused(true, true, false, false));
	EXPECT_FALSE(ComputeWalkingCrossRefused(true, false, true, false));
	EXPECT_FALSE(ComputeWalkingCrossRefused(false, true, true, false));	// [Doruk-Aksoy] a use or an impact is not a cross
}

// [Doruk-Aksoy] A colour key keeps its rgb and gains the alpha that marks it set, whatever bits ride above.
TEST(UdmfKeysCompute, AColorKeyIsHeldWithItsSetMark)
{
	EXPECT_EQ(0xff123456u, ComputeUdmfColorKey(0x123456));
	EXPECT_EQ(0xff000000u, ComputeUdmfColorKey(0));
	EXPECT_EQ(0xffabcdefu, ComputeUdmfColorKey((int)0x7fabcdef));
}

// [Doruk-Aksoy] An unset slot multiplies by white and adds black, so a zeroed sector changes nothing.
TEST(UdmfKeysCompute, UnsetSlotsAreWhiteAndBlack)
{
	EXPECT_EQ(0xffffffu, ComputeSpecialColor(0));
	EXPECT_EQ(0x804020u, ComputeSpecialColor(0xff804020u));
	EXPECT_EQ(0x000000u, ComputeSpecialColor(0xff000000u));	// [Doruk-Aksoy] set to black is black, not unset
	EXPECT_EQ(0u, ComputeAdditiveColor(0));
	EXPECT_EQ(0x102030u, ComputeAdditiveColor(0xff102030u));
}

// [Doruk-Aksoy] Any colour off white or any added colour marks the surface coloured.
TEST(UdmfKeysCompute, OnlyAChangingColourMarksASurface)
{
	EXPECT_FALSE(ComputeSurfaceColored({ 0xffffffu, 0xffffffu, 0u }));
	EXPECT_TRUE(ComputeSurfaceColored({ 0xff0000u, 0xffffffu, 0u }));
	EXPECT_TRUE(ComputeSurfaceColored({ 0xffffffu, 0x00ff00u, 0u }));
	EXPECT_TRUE(ComputeSurfaceColored({ 0xffffffu, 0xffffffu, 0x000010u }));
}

// [Doruk-Aksoy] The tint slot carries every colour exactly, -1 for one colour and -2 for a gradient.
TEST(UdmfKeysCompute, TheTintSlotCarriesTheColoursExactly)
{
	float t[4];
	ComputeSurfaceColorTint({ 0xffffffu, 0xffffffu, 0x010203u }, t);
	EXPECT_EQ(16777215.f, t[0]);
	EXPECT_EQ(16777215.f, t[1]);
	EXPECT_EQ(66051.f, t[2]);
	EXPECT_EQ(-1.f, t[3]);
	ComputeSurfaceColorTint({ 0xff0000u, 0x0000ffu, 0u }, t);
	EXPECT_EQ((float)0xff0000u, t[0]);
	EXPECT_EQ(255.f, t[1]);
	EXPECT_EQ(-2.f, t[3]);
}

// [Doruk-Aksoy] The gradient runs 0 at the top plane to 1 at the bottom, held inside, and a wall with no height reads its top.
TEST(UdmfKeysCompute, TheGradientFractionRunsTopToBottom)
{
	EXPECT_FLOAT_EQ(0.f, ComputeGradientFraction(0.f, 128.f));
	EXPECT_FLOAT_EQ(0.25f, ComputeGradientFraction(32.f, 96.f));
	EXPECT_FLOAT_EQ(1.f, ComputeGradientFraction(128.f, 0.f));
	EXPECT_FLOAT_EQ(0.f, ComputeGradientFraction(-8.f, 136.f));
	EXPECT_FLOAT_EQ(1.f, ComputeGradientFraction(136.f, -8.f));
	EXPECT_FLOAT_EQ(0.f, ComputeGradientFraction(0.f, 0.f));
}

// [Doruk-Aksoy] main.fp adds the colour then multiplies by the material colour, alpha untouched.
TEST(UdmfKeysCompute, ATexelTakesTheAddThenTheMultiply)
{
	float t[4];
	ComputeSurfaceColorTint({ 0xff8000u, 0xff8000u, 0x000040u }, t);
	float rgba[4] = { 0.5f, 0.5f, 0.5f, 0.25f };
	ComputeSurfaceColorTexel(t, 0.75f, rgba);
	EXPECT_FLOAT_EQ(0.5f, rgba[0]);
	EXPECT_FLOAT_EQ(0.5f * 128.f / 255.f, rgba[1]);
	EXPECT_FLOAT_EQ(0.f, rgba[2]);
	EXPECT_FLOAT_EQ(0.25f, rgba[3]);
}

// [Doruk-Aksoy] A gradient mixes the top colour into the bottom one by the fraction; one colour ignores it.
TEST(UdmfKeysCompute, AGradientMixesByTheFraction)
{
	float t[4];
	ComputeSurfaceColorTint({ 0xff0000u, 0x0000ffu, 0u }, t);
	float rgba[4] = { 1.f, 1.f, 1.f, 1.f };
	ComputeSurfaceColorTexel(t, 0.25f, rgba);
	EXPECT_FLOAT_EQ(0.75f, rgba[0]);
	EXPECT_FLOAT_EQ(0.f, rgba[1]);
	EXPECT_FLOAT_EQ(0.25f, rgba[2]);
	ComputeSurfaceColorTint({ 0x00ff00u, 0x00ff00u, 0u }, t);
	float one[4] = { 1.f, 1.f, 1.f, 1.f };
	ComputeSurfaceColorTexel(t, 0.9f, one);
	EXPECT_FLOAT_EQ(0.f, one[0]);
	EXPECT_FLOAT_EQ(1.f, one[1]);
}

// [Doruk-Aksoy] Modulate scales each channel by the other's out of 255 and keeps the colour's top byte, so white changes nothing.
TEST(UdmfKeysCompute, ModulateScalesEachChannel)
{
	EXPECT_EQ(0xff804020u, ComputeModulateColor(0xff804020u, 0xffffffu));
	EXPECT_EQ(0x00ff8000u, ComputeModulateColor(0x00ffffffu, 0xff8000u));
	EXPECT_EQ(0x00402010u, ComputeModulateColor(0x00804020u, 0x808080u));
	EXPECT_EQ(0x12000000u, ComputeModulateColor(0x12ffffffu, 0u));
}

// [Doruk-Aksoy] White packs to 2^24 - 1, which a float rounds up to 2^24 once half is added; an add alone must keep the texel's own colour.
TEST(UdmfKeysCompute, WhiteSurvivesTheTintSlot)
{
	float t[4];
	ComputeSurfaceColorTint({ 0xffffffu, 0xffffffu, 0x003050u }, t);
	float rgba[4] = { 0.25f, 0.25f, 0.25f, 1.f };
	ComputeSurfaceColorTexel(t, 0.f, rgba);
	EXPECT_FLOAT_EQ(0.25f, rgba[0]);
	EXPECT_FLOAT_EQ(0.25f + 48.f / 255.f, rgba[1]);
	EXPECT_FLOAT_EQ(0.25f + 80.f / 255.f, rgba[2]);
}

// [Doruk-Aksoy] A relative part light adds to the side's, which stays relative.
TEST(UdmfKeysCompute, ARelativePartLightAddsToTheSides)
{
	const SidePartLight l = ComputeSidePartLight(16, false, -40, false);
	EXPECT_EQ(-24, l.light);
	EXPECT_FALSE(l.absolute);
}

// [Doruk-Aksoy] On an absolute side the part's light still adds, and the sum is absolute.
TEST(UdmfKeysCompute, APartLightOnAnAbsoluteSideAddsAndIsAbsolute)
{
	const SidePartLight l = ComputeSidePartLight(180, true, 40, false);
	EXPECT_EQ(220, l.light);
	EXPECT_TRUE(l.absolute);
}

// [Doruk-Aksoy] An absolute part leaves the side's light out, on a relative side or an absolute one.
TEST(UdmfKeysCompute, AnAbsolutePartLightStandsAlone)
{
	const SidePartLight relativeSide = ComputeSidePartLight(-32, false, 96, true);
	EXPECT_EQ(96, relativeSide.light);
	EXPECT_TRUE(relativeSide.absolute);
	const SidePartLight absoluteSide = ComputeSidePartLight(200, true, 40, true);
	EXPECT_EQ(40, absoluteSide.light);
	EXPECT_TRUE(absoluteSide.absolute);
}

// [Doruk-Aksoy] With no part light the side's own light and flag come back as they were.
TEST(UdmfKeysCompute, NoPartLightLeavesTheSidesLight)
{
	const SidePartLight l = ComputeSidePartLight(24, false, 0, false);
	EXPECT_EQ(24, l.light);
	EXPECT_FALSE(l.absolute);
}

// [Doruk-Aksoy] A table nothing was added to answers every key with none.
TEST(UdmfKeysCompute, AnEmptySparseTableHoldsNothing)
{
	SparseTable<int> t;
	EXPECT_EQ(NULL, ComputeSparseFind(t, 0));
	EXPECT_EQ(NULL, ComputeSparseFind(t, -1));
	EXPECT_TRUE(t.present.empty());
}

// [Doruk-Aksoy] Keys added out of order are each found, a neighbour without one is not, and adding again keeps the value.
TEST(UdmfKeysCompute, ASparseTableFindsWhatWasAdded)
{
	SparseTable<int> t;
	ComputeSparseAdd(t, 40) = 4;
	ComputeSparseAdd(t, 3) = 1;
	ComputeSparseAdd(t, 17) = 2;
	EXPECT_EQ(0, ComputeSparseAdd(t, 9));
	EXPECT_EQ(2, ComputeSparseAdd(t, 17));
	ASSERT_NE((const int *)NULL, ComputeSparseFind(t, 3));
	EXPECT_EQ(1, *ComputeSparseFind(t, 3));
	EXPECT_EQ(2, *ComputeSparseFind(t, 17));
	EXPECT_EQ(4, *ComputeSparseFind(t, 40));
	EXPECT_EQ(NULL, ComputeSparseFind(t, 16));
	EXPECT_EQ(NULL, ComputeSparseFind(t, 41));
	EXPECT_EQ(NULL, ComputeSparseFind(t, 4000));
	EXPECT_EQ(NULL, ComputeSparseFind(t, -3));
	EXPECT_EQ(6u, t.present.size());
	EXPECT_EQ(4u, t.keys.size());
	ComputeSparseClear(t);
	EXPECT_EQ(NULL, ComputeSparseFind(t, 3));
	EXPECT_TRUE(t.present.empty() && t.keys.empty() && t.values.empty());
}

static const unsigned kUnsetWalls[2] = { 0u, 0u };

// [Doruk-Aksoy] No keys anywhere leave a wall white with nothing added, so its tint slot stays empty.
TEST(UdmfKeysCompute, AWallWithoutKeysIsUncoloured)
{
	const WallColors w = ComputeWallColors(kUnsetWalls, 0u, NULL);
	EXPECT_EQ(0xffffffu, w.colors.top);
	EXPECT_EQ(0xffffffu, w.colors.bottom);
	EXPECT_EQ(0u, w.colors.add);
	EXPECT_FALSE(w.clamp);
	EXPECT_FALSE(ComputeSurfaceColored(w.colors));
}

// [Doruk-Aksoy] Without its own keys a part takes its sector's walltop over wallbottom and the walls add.
TEST(UdmfKeysCompute, AWallTakesItsSectorsColours)
{
	const unsigned sector[2] = { ComputeUdmfColorKey(0xff0000), ComputeUdmfColorKey(0x0000ff) };
	const SidePartColorKeys clampOnly = { { 0u, 0u }, 0u, kPartClampGradient };
	const WallColors w = ComputeWallColors(sector, ComputeUdmfColorKey(0x101010), &clampOnly);
	EXPECT_EQ(0xff0000u, w.colors.top);
	EXPECT_EQ(0x0000ffu, w.colors.bottom);
	EXPECT_EQ(0x101010u, w.colors.add);
	EXPECT_TRUE(w.clamp);
}

// [Doruk-Aksoy] Own colours replace the sector's, and a lowercolor left unset (alpha 0) turns the gradient off as UZDoom's shader does.
TEST(UdmfKeysCompute, OwnColoursReplaceTheSectorsAndAnUnsetLowerIsNoGradient)
{
	const unsigned sector[2] = { ComputeUdmfColorKey(0xff0000), ComputeUdmfColorKey(0x0000ff) };
	const SidePartColorKeys both = { { ComputeUdmfColorKey(0x00ff00), ComputeUdmfColorKey(0x808080) }, 0u, kPartOwnColors | kPartClampGradient };
	WallColors w = ComputeWallColors(sector, 0u, &both);
	EXPECT_EQ(0x00ff00u, w.colors.top);
	EXPECT_EQ(0x808080u, w.colors.bottom);
	EXPECT_TRUE(w.clamp);
	const SidePartColorKeys upperOnly = { { ComputeUdmfColorKey(0x00ff00), 0u }, 0u, kPartOwnColors | kPartClampGradient };
	w = ComputeWallColors(sector, 0u, &upperOnly);
	EXPECT_EQ(0x00ff00u, w.colors.top);
	EXPECT_EQ(0x00ff00u, w.colors.bottom);
	EXPECT_FALSE(w.clamp);
	const SidePartColorKeys lowerOnly = { { 0u, ComputeUdmfColorKey(0x00ff00) }, 0u, kPartOwnColors };
	w = ComputeWallColors(sector, 0u, &lowerOnly);
	EXPECT_EQ(0u, w.colors.top);
	EXPECT_EQ(0x00ff00u, w.colors.bottom);
}

// [Doruk-Aksoy] Colours set without useowncolors stay unused, as a later useowncolors = false leaves them.
TEST(UdmfKeysCompute, OwnColoursNeedTheirFlag)
{
	const SidePartColorKeys off = { { ComputeUdmfColorKey(0x00ff00), ComputeUdmfColorKey(0x808080) }, ComputeUdmfColorKey(0x202020), 0u };
	const WallColors w = ComputeWallColors(kUnsetWalls, 0u, &off);
	EXPECT_FALSE(ComputeSurfaceColored(w.colors));
}

// [Doruk-Aksoy] flipgradient swaps the two colours, nogradient keeps the first, and both together keep the second.
TEST(UdmfKeysCompute, FlipAndNoGradientPickTheSlots)
{
	const unsigned sector[2] = { ComputeUdmfColorKey(0xff0000), ComputeUdmfColorKey(0x0000ff) };
	SidePartColorKeys k = { { 0u, 0u }, 0u, kPartFlipGradient };
	WallColors w = ComputeWallColors(sector, 0u, &k);
	EXPECT_EQ(0x0000ffu, w.colors.top);
	EXPECT_EQ(0xff0000u, w.colors.bottom);
	k.flags = kPartNoGradient | kPartClampGradient;
	w = ComputeWallColors(sector, 0u, &k);
	EXPECT_EQ(0xff0000u, w.colors.top);
	EXPECT_EQ(0xff0000u, w.colors.bottom);
	EXPECT_FALSE(w.clamp);
	k.flags = kPartNoGradient | kPartFlipGradient;
	w = ComputeWallColors(sector, 0u, &k);
	EXPECT_EQ(0x0000ffu, w.colors.top);
	EXPECT_EQ(0x0000ffu, w.colors.bottom);
}

// [Doruk-Aksoy] useowncoloradd takes the part's add over the sector's, black when the part set none.
TEST(UdmfKeysCompute, AnOwnAddReplacesTheSectors)
{
	SidePartColorKeys k = { { 0u, 0u }, ComputeUdmfColorKey(0x400000), kPartOwnAdd };
	EXPECT_EQ(0x400000u, ComputeWallColors(kUnsetWalls, ComputeUdmfColorKey(0x000040), &k).colors.add);
	k.add = 0u;
	EXPECT_EQ(0u, ComputeWallColors(kUnsetWalls, ComputeUdmfColorKey(0x000040), &k).colors.add);
	k.flags = 0u;
	EXPECT_EQ(0x000040u, ComputeWallColors(kUnsetWalls, ComputeUdmfColorKey(0x000040), &k).colors.add);
}

// [Doruk-Aksoy] A plane's terms give the height the glow shader measures from: z = -(d + a x + b y) / c.
TEST(UdmfKeysCompute, PlaneTermsGiveTheGlowShadersHeight)
{
	const float c = -0.8f, plane[4] = { 0.6f, 0.f, 1.f / c, 96.f };
	float terms[3];
	ComputePlaneHeightTerms(plane, terms);
	const float x = 40.f, y = -24.f;
	EXPECT_FLOAT_EQ(-(plane[3] + plane[0] * x + plane[1] * y) * plane[2], terms[0] * x + terms[1] * y + terms[2]);
	const float level[4] = { 0.f, 0.f, -1.f, 128.f };
	ComputePlaneHeightTerms(level, terms);
	EXPECT_FLOAT_EQ(128.f, terms[0] * x + terms[1] * y + terms[2]);
}

// [Doruk-Aksoy] Each of UZDoom's 24 sidedef colour keys names its kind, part and flag, in any case; other keys are not colour keys.
TEST(UdmfKeysCompute, SideColorKeysAreRecognised)
{
	int kind = -1, part = -1;
	unsigned flag = 99u;
	ASSERT_TRUE(ComputeSideColorKey("uppercolor_top", kind, part, flag));
	EXPECT_EQ(kSideKeyUpperColor, kind); EXPECT_EQ(0, part); EXPECT_EQ(0u, flag);
	ASSERT_TRUE(ComputeSideColorKey("LowerColor_Mid", kind, part, flag));
	EXPECT_EQ(kSideKeyLowerColor, kind); EXPECT_EQ(1, part);
	ASSERT_TRUE(ComputeSideColorKey("coloradd_bottom", kind, part, flag));
	EXPECT_EQ(kSideKeyAdd, kind); EXPECT_EQ(2, part);
	const struct { const char *key; unsigned flag; } flags[] = { { "useowncolors_mid", kPartOwnColors }, { "useowncoloradd_top", kPartOwnAdd },
		{ "nogradient_bottom", kPartNoGradient }, { "flipgradient_top", kPartFlipGradient }, { "clampgradient_mid", kPartClampGradient } };
	for (const auto &f : flags)
	{
		ASSERT_TRUE(ComputeSideColorKey(f.key, kind, part, flag)) << f.key;
		EXPECT_EQ(kSideKeyFlag, kind);
		EXPECT_EQ(f.flag, flag);
	}
	EXPECT_FALSE(ComputeSideColorKey("light_top", kind, part, flag));
	EXPECT_FALSE(ComputeSideColorKey("coloradd_walls", kind, part, flag));
	EXPECT_FALSE(ComputeSideColorKey("uppercolor_topper", kind, part, flag));
	EXPECT_FALSE(ComputeSideColorKey("uppercolor_", kind, part, flag));
	EXPECT_FALSE(ComputeSideColorKey("", kind, part, flag));
}

// [Doruk-Aksoy] A part colour turns own colours on, a later useowncolors = false off again, and an add waits for its own flag.
TEST(UdmfKeysCompute, SideColorKeysApplyInOrder)
{
	SidePartColorKeys k = { { 0u, 0u }, 0u, 0u };
	ComputeApplySideColorKey(k, kSideKeyLowerColor, 0u, 0x123456);
	EXPECT_EQ(ComputeUdmfColorKey(0x123456), k.color[1]);
	EXPECT_EQ(0u, k.color[0]);
	EXPECT_EQ((unsigned)kPartOwnColors, k.flags);
	ComputeApplySideColorKey(k, kSideKeyUpperColor, 0u, 0xabcdef);
	EXPECT_EQ(ComputeUdmfColorKey(0xabcdef), k.color[0]);
	ComputeApplySideColorKey(k, kSideKeyFlag, kPartOwnColors, 0);
	EXPECT_EQ(0u, k.flags);
	ComputeApplySideColorKey(k, kSideKeyAdd, 0u, 0x0000ff);
	EXPECT_EQ(ComputeUdmfColorKey(0x0000ff), k.add);
	EXPECT_EQ(0u, k.flags);
	ComputeApplySideColorKey(k, kSideKeyFlag, kPartClampGradient, 1);
	EXPECT_EQ((unsigned)kPartClampGradient, k.flags);
}

// [Doruk-Aksoy] An unclamped gradient spans the front sector, a clamped upper the two ceilings, a middle the back sector and a lower the two floors.
TEST(UdmfKeysCompute, GradientPlanesFollowThePart)
{
	int p[2];
	ComputeGradientPlanes(1, false, p);
	EXPECT_EQ(kFrontCeiling, p[0]); EXPECT_EQ(kFrontFloor, p[1]);
	ComputeGradientPlanes(0, true, p);
	EXPECT_EQ(kFrontCeiling, p[0]); EXPECT_EQ(kBackCeiling, p[1]);
	ComputeGradientPlanes(1, true, p);
	EXPECT_EQ(kBackCeiling, p[0]); EXPECT_EQ(kBackFloor, p[1]);
	ComputeGradientPlanes(2, true, p);
	EXPECT_EQ(kBackFloor, p[0]); EXPECT_EQ(kFrontFloor, p[1]);
}
