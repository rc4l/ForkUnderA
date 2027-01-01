// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>

#include "features/levelmesh/computation/wallcache_compute.h"
#include "features/surfaces/walltypes.h"   // [rc4l] RENDERWALL_*

using namespace zx::levelmesh;

static WallCacheStamp Stamp()
{
	WallCacheStamp s;
	s.frontDirty = 7;
	s.backDirty = 3;
	s.sideDirty = 11;
	return s;
}

static WallCacheEligibility Eligible()
{
	WallCacheEligibility e;
	e.isPolyobject = false;
	e.hasHeightsec = false;
	e.hasFFloors = false;
	e.producesPortal = false;
	e.inArea = false;
	return e;
}

// ---- stamp equality --------------------------------------------------------

TEST(WallCache, IdenticalStampsMatch)
{
	EXPECT_TRUE(ComputeStampsEqual(Stamp(), Stamp()));
}

TEST(WallCache, AnyCounterBumpInvalidates)
{
	// A door opening bumps its sector's counter; a switch bumps the side's. Missing any one of the
	// three would leave a wall rendering last frame's geometry.
	{ WallCacheStamp s = Stamp(); s.frontDirty++; EXPECT_FALSE(ComputeStampsEqual(Stamp(), s)); }
	{ WallCacheStamp s = Stamp(); s.backDirty++;  EXPECT_FALSE(ComputeStampsEqual(Stamp(), s)); }
	{ WallCacheStamp s = Stamp(); s.sideDirty++;  EXPECT_FALSE(ComputeStampsEqual(Stamp(), s)); }
}

TEST(WallCache, OneSidedLinesUseZeroForTheBackCounter)
{
	// gl_WallCacheBuildStamp writes 0 for a missing back sector; two one-sided segs must still compare equal.
	WallCacheStamp a = Stamp(); a.backDirty = 0;
	WallCacheStamp b = Stamp(); b.backDirty = 0;
	EXPECT_TRUE(ComputeStampsEqual(a, b));
}

TEST(WallCache, CountersAreComparedNotOrdered)
{
	// The counter only ever has to differ, never to be greater -- it may wrap on a long-running
	// level, and a wrapped-but-different value must still invalidate.
	WallCacheStamp a = Stamp(); a.frontDirty = 2147483647;
	WallCacheStamp b = Stamp(); b.frontDirty = -2147483647 - 1;   // the wrap
	EXPECT_FALSE(ComputeStampsEqual(a, b));
}

// ---- eligibility -----------------------------------------------------------

TEST(WallCache, AnOrdinaryStaticSegIsCacheable)
{
	EXPECT_TRUE(ComputeIsCacheable(Eligible()));
}

TEST(WallCache, EachDisqualifierBlocksCaching)
{
	{ WallCacheEligibility e = Eligible(); e.isPolyobject   = true; EXPECT_FALSE(ComputeIsCacheable(e)); }
	{ WallCacheEligibility e = Eligible(); e.hasHeightsec   = true; EXPECT_FALSE(ComputeIsCacheable(e)); }
	{ WallCacheEligibility e = Eligible(); e.hasFFloors     = true; EXPECT_FALSE(ComputeIsCacheable(e)); }
	{ WallCacheEligibility e = Eligible(); e.producesPortal = true; EXPECT_FALSE(ComputeIsCacheable(e)); }
	{ WallCacheEligibility e = Eligible(); e.inArea         = true; EXPECT_FALSE(ComputeIsCacheable(e)); }
}

// ---- the combined reuse decision -------------------------------------------

TEST(WallCache, ReuseNeedsEligibilityCacheAndAMatchingStamp)
{
	const WallCacheStamp s = Stamp();
	EXPECT_TRUE(ComputeCanReuse(Eligible(), true, s, s));
}

TEST(WallCache, NothingCachedYetMeansNoReuse)
{
	const WallCacheStamp s = Stamp();
	EXPECT_FALSE(ComputeCanReuse(Eligible(), false, s, s));
}

TEST(WallCache, IneligibleSegNeverReusesEvenWithAMatchingStamp)
{
	// A view-dependent seg can produce identical inputs and still need regenerating, because what
	// changed is the viewpoint rather than the map.
	WallCacheEligibility e = Eligible();
	e.hasHeightsec = true;
	const WallCacheStamp s = Stamp();
	EXPECT_FALSE(ComputeCanReuse(e, true, s, s));
}

// [rc4l] WDI01's bathroom mirror: the map bake gave the mirror line its wall, which hid the mirror drawn on the same plane.
TEST(WallCache, AOneSidedMirrorLineIsAMirrorNotAWall)
{
	EXPECT_TRUE(ComputeIsMirrorWall(kLineMirror, true, true));
	EXPECT_FALSE(ComputeIsMirrorWall(kLineMirror, false, true));   // [rc4l] GL mirrors only a one-sided middle
	EXPECT_FALSE(ComputeIsMirrorWall(kLineMirror, true, false));   // [rc4l] r_mirrors off draws the wall
	EXPECT_FALSE(ComputeIsMirrorWall(0, true, true));
}

TEST(WallCache, ChangedStampBlocksReuse)
{
	WallCacheStamp cur = Stamp();
	cur.frontDirty++;   // a door coming down bumps its sector's counter
	EXPECT_FALSE(ComputeCanReuse(Eligible(), true, Stamp(), cur));
}

// [rc4l] WDI06's window is an upper texture, RWIND8: GL draws it unmasked, so its see-through texels come out black rather than showing the room behind.
TEST(WallCache, UpperLowerAndOneSidedMiddlesAreDrawnUnmasked)
{
	for (int t : { kRenderWallTop, kRenderWallM1S, kRenderWallBottom, kRenderWallMirrorSurface })
		EXPECT_TRUE(ComputeWallPlainPass(t)) << t;
	// [rc4l] A two-sided middle, its no-fog twin, a 3D floor's side, sky and portals are all something else.
	for (int t : { 0, 3, 5, 6, 7, 11, 13, 15, 16 })
		EXPECT_FALSE(ComputeWallPlainPass(t)) << t;
}

// [rc4l] WDI09's slime floor scrolled every tic and no counter the flat bake read ever moved, so it froze at its first offset.
TEST(WallCache, ACounterReadsChangedOnceEachTimeItMoves)
{
	int seen = 4;
	EXPECT_FALSE(ComputeTakeChange(seen, 4));
	EXPECT_TRUE(ComputeTakeChange(seen, 5));
	EXPECT_EQ(5, seen);
	EXPECT_FALSE(ComputeTakeChange(seen, 5));
}

// [Doruk-Aksoy] ZDCMP2's boss arena moves two 3D floors in one sector, which re-baked its 48 walls twice a frame.
TEST(WallCache, AWallBakesOnceAPassUnlessARelightMeetsAMove)
{
	PassBake b;
	EXPECT_TRUE(ComputeBakeInPass(b, 1, false));   // [Doruk-Aksoy] first ask in the pass, a relight
	EXPECT_FALSE(ComputeBakeInPass(b, 1, false));
	EXPECT_TRUE(ComputeBakeInPass(b, 1, true)) << "a move after a relight needs the full bake";
	EXPECT_FALSE(ComputeBakeInPass(b, 1, true));
	EXPECT_FALSE(ComputeBakeInPass(b, 1, false)) << "the full bake lit it too";
	EXPECT_TRUE(ComputeBakeInPass(b, 2, false));   // [Doruk-Aksoy] a new pass asks afresh
	EXPECT_FALSE(b.derived);
	EXPECT_TRUE(ComputeBakeInPass(b, 3, true));
	EXPECT_TRUE(b.derived);
}

// [Doruk-Aksoy] A lift leaves a seg the pass already re-derived alone, and only a re-derive in this pass counts.
TEST(WallCache, ALiftSkipsOnlyASegThisPassReDerived)
{
	PassBake b;
	EXPECT_FALSE(ComputeDerivedInPass(b, 0));
	EXPECT_FALSE(ComputeDerivedInPass(b, 1));
	ComputeBakeInPass(b, 1, false);
	EXPECT_FALSE(ComputeDerivedInPass(b, 1)) << "a relight placed nothing";
	ComputeBakeInPass(b, 1, true);
	EXPECT_TRUE(ComputeDerivedInPass(b, 1));
	EXPECT_FALSE(ComputeDerivedInPass(b, 2));
}

// [Doruk-Aksoy] A wall between two moved sectors lifts once a pass, and its lift stops neither a relight nor a re-derive asked later in it.
TEST(WallCache, AWallLiftsOnceAPassAndStillBakesInIt)
{
	PassBake b;
	EXPECT_FALSE(ComputeLiftedInPass(b, 0)) << "outside a pass every ask lifts";
	EXPECT_FALSE(ComputeLiftedInPass(b, 1));
	b.liftedPass = 1;
	EXPECT_TRUE(ComputeLiftedInPass(b, 1));
	EXPECT_FALSE(ComputeLiftedInPass(b, 2));
	EXPECT_FALSE(ComputeDerivedInPass(b, 1));
	EXPECT_TRUE(ComputeBakeInPass(b, 1, false));
	EXPECT_TRUE(ComputeBakeInPass(b, 1, true));
	EXPECT_TRUE(ComputeLiftedInPass(b, 1));
}

// [Doruk-Aksoy] A lift is for planes that moved alone; a new light, colour, fog or flat with the move bakes the walls again.
TEST(WallCache, OnlyAMoveAloneLetsTheWallsLift)
{
	int mapA = 0, mapB = 0;
	const SectorLook was = { 160, 100, 200, 7, 8, &mapA, 0 };
	SectorLook now = was;
	EXPECT_FALSE(ComputeSectorOnlyMoved(was, now));
	now.floorD = 90;
	EXPECT_TRUE(ComputeSectorOnlyMoved(was, now));
	now.ceilD = 210;
	EXPECT_TRUE(ComputeSectorOnlyMoved(was, now));
	now.light = 96;
	EXPECT_FALSE(ComputeSectorOnlyMoved(was, now));
	now = was; now.floorD = 90; now.floorPic = 9;
	EXPECT_FALSE(ComputeSectorOnlyMoved(was, now));
	now = was; now.ceilD = 90; now.colormap = &mapB;
	EXPECT_FALSE(ComputeSectorOnlyMoved(was, now));
	now = was; now.light = 96;
	EXPECT_FALSE(ComputeSectorOnlyMoved(was, now));
	now = was; now.floorD = 90; now.eachPlane[1].glowColor = 0xff0000;   // [MGOOOOOO] a glow given as the floor moves
	EXPECT_FALSE(ComputeSectorOnlyMoved(was, now));
}

// [MGOOOOOO] Sector_SetPlaneReflection, Sector_SetTranslucent and SetSectorGlow after the first bake read as nothing changed, so none of them showed until the sector moved.
TEST(WallCache, EachPartOfAPlanesLookAsksForItsBake)
{
	int mapA = 0;
	const SectorLook was = { 160, 100, 200, 7, 8, &mapA, 0 };
	for (int p = 0; p < 2; p++)
	{
		SectorLook now = was;
		now.eachPlane[p].reflection = 0.5f;
		EXPECT_EQ(kSectorRelit, ComputeSectorRebake(was, now));
		now = was; now.eachPlane[p].alpha = 32768;
		EXPECT_EQ(kSectorRelit, ComputeSectorRebake(was, now));
		now = was; now.eachPlane[p].light = -32;
		EXPECT_EQ(kSectorRelit, ComputeSectorRebake(was, now));
		now = was; now.eachPlane[p].flags = 1;
		EXPECT_EQ(kSectorRelit, ComputeSectorRebake(was, now));
		now = was; now.eachPlane[p].glowColor = 0xff0000;
		EXPECT_EQ(kSectorRetextured, ComputeSectorRebake(was, now));
		now = was; now.eachPlane[p].glowHeight = 64.f;
		EXPECT_EQ(kSectorRetextured, ComputeSectorRebake(was, now));
		now.floorD = 90;
		EXPECT_EQ(kSectorMoved, ComputeSectorRebake(was, now));
	}
}

// [rc4l] WDI19's pool: a script tinted the water's control sector blue after the bake, and no change the sweep compared showed it, so the floor under the water stayed grey.
TEST(WallCache, ASectorsRecolourIsARelightAndItsMoveIsARebake)
{
	int mapA = 0, mapB = 0;
	const SectorLook was = { 160, 100, 200, 7, 8, &mapA, 0 };
	SectorLook now = was;
	EXPECT_EQ(kSectorSame, ComputeSectorRebake(was, now));
	now.colormap = &mapB;
	EXPECT_EQ(kSectorRelit, ComputeSectorRebake(was, now));
	now = was; now.light = 96;
	EXPECT_EQ(kSectorRelit, ComputeSectorRebake(was, now));
	now = was; now.fogDensity = 64;   // [Doruk-Aksoy] a script's SetFogDensity
	EXPECT_EQ(kSectorRelit, ComputeSectorRebake(was, now));
	now = was; now.ceilPic = 9;
	EXPECT_EQ(kSectorRetextured, ComputeSectorRebake(was, now));
	now = was; now.floorPic = 9; now.light = 96;
	EXPECT_EQ(kSectorRetextured, ComputeSectorRebake(was, now));  // [rc4l] the stronger need wins
	now = was; now.ceilD = 210;
	EXPECT_EQ(kSectorMoved, ComputeSectorRebake(was, now));
	now = was; now.floorD = 90; now.floorPic = 9;
	EXPECT_EQ(kSectorMoved, ComputeSectorRebake(was, now));
}

// [rc4l] A plain sidedef: STARTAN2 on every part, no offset, unit scale.
static SideLook PlainSide()
{
	SideLook s;
	for (int p = 0; p < 3; p++) { s.tex[p] = 7; s.xoff[p] = s.yoff[p] = 0; s.xscale[p] = s.yscale[p] = 65536; }
	s.light = 0; s.flags = 0;
	return s;
}

// [rc4l] AOW03's 101 scrolling walls were baked again every frame while only their offsets moved.
TEST(WallCache, AnOffsetAloneIsAScrollOfThePiecesAlreadyBaked)
{
	const SideLook baked = PlainSide();
	EXPECT_EQ(kSideSame, ComputeSideChange(baked, baked));
	for (int p = 0; p < 3; p++)
	{
		SideLook across = baked; across.xoff[p] = 8 * 65536;
		EXPECT_EQ(kSideScrolled, ComputeSideChange(baked, across));
		SideLook down = baked; down.yoff[p] = -3 * 65536;
		EXPECT_EQ(kSideScrolled, ComputeSideChange(baked, down));
	}
}

TEST(WallCache, ANewTextureOrScaleOnAnyPartIsABake)
{
	const SideLook baked = PlainSide();
	for (int p = 0; p < 3; p++)
	{
		SideLook switched = baked; switched.tex[p] = 9; switched.xoff[0] = 65536;
		EXPECT_EQ(kSideRebuild, ComputeSideChange(baked, switched));
		SideLook wider = baked; wider.xscale[p] = 2 * 65536;
		EXPECT_EQ(kSideRebuild, ComputeSideChange(baked, wider));
		SideLook taller = baked; taller.yscale[p] = 32768;
		EXPECT_EQ(kSideRebuild, ComputeSideChange(baked, taller));
	}
}

// [rc4l] walllight: a Transfer_WallLight change marks the sidedef like a scroll does, and taking it for a scroll left the wall unlit.
TEST(WallCache, ASidesOwnLightOrFlagsChangingIsABake)
{
	const SideLook baked = PlainSide();
	SideLook lit = baked; lit.light = 64;
	EXPECT_EQ(kSideRebuild, ComputeSideChange(baked, lit));
	SideLook flagged = baked; flagged.flags = 4; flagged.xoff[1] = 65536;
	EXPECT_EQ(kSideRebuild, ComputeSideChange(baked, flagged));
}

TEST(WallCache, AScrollPastTheLimitGoesBackIntoTheVertices)
{
	EXPECT_TRUE(ComputeScrollInRange(0.f, 0.f));
	EXPECT_TRUE(ComputeScrollInRange(kMaxScrollShift, -kMaxScrollShift));
	EXPECT_FALSE(ComputeScrollInRange(kMaxScrollShift + 1.f, 0.f));
	EXPECT_FALSE(ComputeScrollInRange(-kMaxScrollShift - 1.f, 0.f));
	EXPECT_FALSE(ComputeScrollInRange(0.f, kMaxScrollShift + 1.f));
	EXPECT_FALSE(ComputeScrollInRange(0.f, -kMaxScrollShift - 1.f));
}

// [rc4l] The bake, its reshade and the decals all took a middle's kind from one rule spelled three times.
TEST(WallCacheCompute, APartIsDrawnAsItsKindOfWallPiece)
{
	EXPECT_EQ(RENDERWALL_TOP, ComputePartRenderType(kPartUpper, true));
	EXPECT_EQ(RENDERWALL_BOTTOM, ComputePartRenderType(kPartLower, false));
	EXPECT_EQ(RENDERWALL_M2S, ComputePartRenderType(kPartMiddle, true));
	EXPECT_EQ(RENDERWALL_M1S, ComputePartRenderType(kPartMiddle, false));
	EXPECT_EQ(RENDERWALL_NONE, ComputePartRenderType(kWallParts, true));
	EXPECT_EQ(RENDERWALL_NONE, ComputePartRenderType(-1, false));
}

// [Doruk-Aksoy] An upper takes the top's UDMF light, a lower the bottom's and a middle the middle's, where every part once took the side's alone.
TEST(WallCacheCompute, AWallPartTakesItsSidePartsLight)
{
	EXPECT_EQ(kSideTop, ComputeWallPartSide(kPartUpper));
	EXPECT_EQ(kSideBottom, ComputeWallPartSide(kPartLower));
	EXPECT_EQ(kSideMid, ComputeWallPartSide(kPartMiddle));
}

// [Doruk-Aksoy] A reshaded slot is lit by its part's light, and a 3D floor's face by the upper's.
TEST(WallCacheCompute, ASlotIsLitByItsPartAndAFaceByTheUpper)
{
	const int bands = 5, ff0 = 3 * bands;
	EXPECT_EQ(kSideTop, ComputeSlotSide(0, bands, ff0));
	EXPECT_EQ(kSideTop, ComputeSlotSide(bands - 1, bands, ff0));
	EXPECT_EQ(kSideBottom, ComputeSlotSide(bands, bands, ff0));
	EXPECT_EQ(kSideMid, ComputeSlotSide(2 * bands + 4, bands, ff0));
	EXPECT_EQ(kSideTop, ComputeSlotSide(ff0, bands, ff0));
	EXPECT_EQ(kSideTop, ComputeSlotSide(ff0 + 7, bands, ff0));
	EXPECT_EQ(kSideMid, ComputeSlotSide(ff0 + 7, bands, ff0, kSideMid));
	EXPECT_EQ(kSideBottom, ComputeSlotSide(bands, bands, ff0, kSideMid));
}
