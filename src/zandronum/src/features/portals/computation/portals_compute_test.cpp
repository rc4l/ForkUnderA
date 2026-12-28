// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Each case is a rule of UZDoom's maploader/specials.cpp or playsim/portal.cpp the portal table keeps.

#include <gtest/gtest.h>

#include "features/portals/computation/portals_compute.h"

#include <climits>
#include <vector>

using namespace zx::portaltable;

// ---- line portal spawning -----------------------------------------------------

TEST(PortalsCompute, DefFlagsFollowTheType)
{
	EXPECT_EQ(ComputeLinePortalDefFlags(kPorttVisual), kPortfVisible);
	EXPECT_EQ(ComputeLinePortalDefFlags(kPorttTeleport), kPortfTypeTeleport);
	EXPECT_EQ(ComputeLinePortalDefFlags(kPorttInteractive), kPortfTypeInteractive);
	EXPECT_EQ(ComputeLinePortalDefFlags(kPorttLinked), kPortfTypeInteractive);
}

TEST(PortalsCompute, SetPortalTakesItsTypeAndAlign)
{
	const int args[4] = { 5, 0, kPorttTeleport, kPorgFloor };
	const LinePortalSpawn s = ComputeLinePortalSpawn(kLineSetPortal, args);
	EXPECT_EQ(s.kind, LinePortalSpawnKind::kSingle);
	EXPECT_EQ(s.type, kPorttTeleport);
	EXPECT_EQ(s.align, kPorgFloor);
	EXPECT_EQ(s.defFlags, kPortfTypeTeleport);
	EXPECT_FALSE(s.tagFromLineId);
	EXPECT_EQ(s.matchSpecial, -1);
	EXPECT_FALSE(s.zDemoted);
}

TEST(PortalsCompute, AnAlignOutOfRangeIsAbsolute)
{
	const int high[4] = { 5, 0, kPorttVisual, 3 };
	EXPECT_EQ(ComputeLinePortalSpawn(kLineSetPortal, high).align, kPorgAbsolute);
	const int low[4] = { 5, 0, kPorttVisual, -1 };
	EXPECT_EQ(ComputeLinePortalSpawn(kLineSetPortal, low).align, kPorgAbsolute);
}

TEST(PortalsCompute, ALinkedPortalNeverAligns)
{
	const int args[4] = { 5, 0, kPorttLinked, kPorgCeiling };
	const LinePortalSpawn s = ComputeLinePortalSpawn(kLineSetPortal, args);
	EXPECT_EQ(s.type, kPorttLinked);
	EXPECT_EQ(s.align, kPorgAbsolute);
	EXPECT_EQ(s.defFlags, kPortfTypeInteractive);
}

TEST(PortalsCompute, AnInteractivePortalWithZAlignBecomesTeleport)
{
	const int args[4] = { 5, 0, kPorttInteractive, kPorgCeiling };
	const LinePortalSpawn s = ComputeLinePortalSpawn(kLineSetPortal, args);
	EXPECT_EQ(s.type, kPorttTeleport);
	EXPECT_EQ(s.align, kPorgCeiling);
	EXPECT_EQ(s.defFlags, kPortfTypeTeleport);
	EXPECT_TRUE(s.zDemoted);

	const int flat[4] = { 5, 0, kPorttInteractive, kPorgAbsolute };
	const LinePortalSpawn f = ComputeLinePortalSpawn(kLineSetPortal, flat);
	EXPECT_EQ(f.type, kPorttInteractive);
	EXPECT_FALSE(f.zDemoted);
}

TEST(PortalsCompute, QuickPortalIsLinkedOnArgZeroAndVisualOtherwise)
{
	// [Doruk-Aksoy] Line_QuickPortal ignores arg 2 and 3: a stray type or align on it changes nothing.
	const int linked[4] = { 0, 0, 7, 2 };
	const LinePortalSpawn l = ComputeLinePortalSpawn(kLineQuickPortal, linked);
	EXPECT_EQ(l.kind, LinePortalSpawnKind::kSingle);
	EXPECT_EQ(l.type, kPorttLinked);
	EXPECT_TRUE(l.tagFromLineId);
	EXPECT_EQ(l.matchSpecial, kLineQuickPortal);

	const int visual[4] = { 1, 0, 7, 2 };
	const LinePortalSpawn v = ComputeLinePortalSpawn(kLineQuickPortal, visual);
	EXPECT_EQ(v.type, kPorttVisual);
	EXPECT_EQ(v.align, kPorgAbsolute);
	EXPECT_EQ(v.defFlags, kPortfVisible);
}

TEST(PortalsCompute, EELinkedIsAPairFromTheArgZeroLine)
{
	const int first[4] = { 0, 0, kPorttLinkedEE, 0 };
	const LinePortalSpawn s = ComputeLinePortalSpawn(kLineSetPortal, first);
	EXPECT_EQ(s.kind, LinePortalSpawnKind::kEEPair);
	EXPECT_EQ(s.type, kPorttLinked);
	EXPECT_EQ(s.align, kPorgAbsolute);
	EXPECT_EQ(s.defFlags, kPortfTypeInteractive);

	// [Doruk-Aksoy] The arg 0 = 1 line is the pair's other half, made by the first.
	const int second[4] = { 1, 0, kPorttLinkedEE, 0 };
	EXPECT_EQ(ComputeLinePortalSpawn(kLineSetPortal, second).kind, LinePortalSpawnKind::kNone);
}

TEST(PortalsCompute, AnUndefinedTypeMakesNoPortal)
{
	const int args[4] = { 5, 0, 5, 0 };
	EXPECT_EQ(ComputeLinePortalSpawn(kLineSetPortal, args).kind, LinePortalSpawnKind::kNone);
	const int negative[4] = { 5, 0, -1, 0 };
	EXPECT_EQ(ComputeLinePortalSpawn(kLineSetPortal, negative).kind, LinePortalSpawnKind::kNone);
}

// ---- line portal update ---------------------------------------------------------

static LinePortalState State(int type)
{
	LinePortalState s = { type, 0, ComputeLinePortalDefFlags(type) };
	return s;
}

TEST(PortalsCompute, AOneSidedTraversablePortalBecomesVisual)
{
	const LinePortalUpdate u = ComputeLinePortalUpdate(State(kPorttTeleport), false, false, true, true, kPorttTeleport);
	EXPECT_EQ(u.state.type, kPorttVisual);
	EXPECT_EQ(u.state.defFlags, kPortfVisible);
	EXPECT_EQ(u.state.flags, kPortfVisible);
	EXPECT_EQ(u.warning, LinePortalWarning::kNoBackSector);
}

TEST(PortalsCompute, APolyobjectOrVisualPortalKeepsItsTypeOneSided)
{
	const LinePortalUpdate poly = ComputeLinePortalUpdate(State(kPorttTeleport), false, true, true, true, kPorttTeleport);
	EXPECT_EQ(poly.state.type, kPorttTeleport);
	EXPECT_EQ(poly.warning, LinePortalWarning::kNone);
	const LinePortalUpdate visual = ComputeLinePortalUpdate(State(kPorttVisual), false, false, true, true, kPorttVisual);
	EXPECT_EQ(visual.state.type, kPorttVisual);
	EXPECT_EQ(visual.warning, LinePortalWarning::kNone);
}

TEST(PortalsCompute, NoDestinationSwitchesItOff)
{
	LinePortalState in = State(kPorttInteractive);
	in.flags = kPortfTypeInteractive;
	const LinePortalUpdate u = ComputeLinePortalUpdate(in, true, false, false, false, -1);
	EXPECT_EQ(u.state.flags, 0);
	EXPECT_EQ(u.state.type, kPorttInteractive);
	EXPECT_FALSE(u.linkedDisplacement);
}

TEST(PortalsCompute, AOneWayPortalLosesInteractive)
{
	const LinePortalUpdate u = ComputeLinePortalUpdate(State(kPorttInteractive), true, false, true, false, kPorttVisual);
	EXPECT_EQ(u.state.type, kPorttInteractive);
	EXPECT_EQ(u.state.flags, kPortfTypeTeleport);
	EXPECT_EQ(u.warning, LinePortalWarning::kNone);
}

TEST(PortalsCompute, AOneWayLinkedPortalBecomesTeleport)
{
	const LinePortalUpdate u = ComputeLinePortalUpdate(State(kPorttLinked), true, false, true, false, kPorttLinked);
	EXPECT_EQ(u.state.type, kPorttTeleport);
	EXPECT_EQ(u.state.defFlags, kPortfTypeTeleport);
	EXPECT_EQ(u.state.flags, kPortfTypeTeleport);
	EXPECT_EQ(u.warning, LinePortalWarning::kNoReverse);
}

TEST(PortalsCompute, ALinkedPortalBackToAnotherTypeBecomesInteractive)
{
	const LinePortalUpdate u = ComputeLinePortalUpdate(State(kPorttLinked), true, false, true, true, kPorttTeleport);
	EXPECT_EQ(u.state.type, kPorttInteractive);
	EXPECT_EQ(u.state.flags, kPortfTypeInteractive);
	EXPECT_FALSE(u.linkedDisplacement);
}

TEST(PortalsCompute, ATwoWayLinkedPairTakesADisplacement)
{
	const LinePortalUpdate u = ComputeLinePortalUpdate(State(kPorttLinked), true, false, true, true, kPorttLinked);
	EXPECT_EQ(u.state.type, kPorttLinked);
	EXPECT_EQ(u.state.flags, kPortfTypeInteractive);
	EXPECT_TRUE(u.linkedDisplacement);
}

TEST(PortalsCompute, ATwoWayPortalOfAnotherTypeTakesItsFlags)
{
	const LinePortalUpdate u = ComputeLinePortalUpdate(State(kPorttTeleport), true, false, true, true, kPorttTeleport);
	EXPECT_EQ(u.state.type, kPorttTeleport);
	EXPECT_EQ(u.state.flags, kPortfTypeTeleport);
	EXPECT_FALSE(u.linkedDisplacement);
}

TEST(PortalsCompute, SupportedTypeCapsStrongerPortals)
{
	LinePortalState in = State(kPorttLinked);
	in.flags = kPortfTypeInteractive | kPortfPolyobj;
	const LinePortalState s = ComputeSupportedLinePortal(in, kPorttVisual);
	EXPECT_EQ(s.type, kPorttVisual);
	EXPECT_EQ(s.defFlags, kPortfVisible);
	EXPECT_EQ(s.flags, kPortfVisible);

	const LinePortalState t = ComputeSupportedLinePortal(in, kPorttTeleport);
	EXPECT_EQ(t.type, kPorttTeleport);
	EXPECT_EQ(t.defFlags, kPortfTypeTeleport);
	EXPECT_EQ(t.flags, kPortfTypeTeleport);
}

TEST(PortalsCompute, SupportedTypeKeepsWeakerPortals)
{
	LinePortalState in = State(kPorttVisual);
	in.flags = 0;
	const LinePortalState s = ComputeSupportedLinePortal(in, kPorttVisual);
	EXPECT_EQ(s.type, kPorttVisual);
	EXPECT_EQ(s.flags, 0);
	EXPECT_EQ(s.defFlags, kPortfVisible);
	EXPECT_EQ(kLinePortalTypeSupported, kPorttVisual);
}

// ---- Line_SetPortalTarget ---------------------------------------------------------

TEST(PortalsCompute, ARetargetedPortalTakesItsDefaultFlags)
{
	const LinePortalRetarget r = ComputeLinePortalRetarget(kPorttVisual, kPortfVisible, true, false);
	EXPECT_TRUE(r.changed);
	EXPECT_EQ(r.flags, kPortfVisible);
	EXPECT_FALSE(r.pairInteractive);
	// [Doruk-Aksoy] Leading back only matters to an interactive portal.
	EXPECT_FALSE(ComputeLinePortalRetarget(kPorttTeleport, kPortfTypeTeleport, true, true).pairInteractive);
}

TEST(PortalsCompute, ARetargetToNothingShowsNothing)
{
	const LinePortalRetarget r = ComputeLinePortalRetarget(kPorttVisual, kPortfVisible, false, false);
	EXPECT_TRUE(r.changed);
	EXPECT_EQ(r.flags, 0);
}

TEST(PortalsCompute, ALinkedPortalCannotBeRetargeted)
{
	EXPECT_FALSE(ComputeLinePortalRetarget(kPorttLinked, kPortfTypeInteractive, true, true).changed);
}

TEST(PortalsCompute, AnInteractivePairLeadingBackIsInteractiveBothWays)
{
	const int def = kPortfTypeInteractive & ~kPortfInteractive;
	LinePortalRetarget r = ComputeLinePortalRetarget(kPorttInteractive, def, true, true);
	EXPECT_TRUE(r.pairInteractive);
	EXPECT_EQ(r.flags, def | kPortfInteractive);
	r = ComputeLinePortalRetarget(kPorttInteractive, def, true, false);
	EXPECT_FALSE(r.pairInteractive);
	EXPECT_EQ(r.flags, def);
}

// ---- Sector_SetPortal -------------------------------------------------------------

TEST(PortalsCompute, SectorSetPortalActions)
{
	EXPECT_EQ(ComputeSectorSetPortalAction(0, 0), SectorSetPortalAction::kStack);
	EXPECT_EQ(ComputeSectorSetPortalAction(6, 0), SectorSetPortalAction::kLinkedStack);
	EXPECT_EQ(ComputeSectorSetPortalAction(0, 1), SectorSetPortalAction::kNone);
	EXPECT_EQ(ComputeSectorSetPortalAction(6, 1), SectorSetPortalAction::kNone);
	EXPECT_EQ(ComputeSectorSetPortalAction(3, 0), SectorSetPortalAction::kPlane);
	EXPECT_EQ(ComputeSectorSetPortalAction(4, 1), SectorSetPortalAction::kHorizon);
	EXPECT_EQ(ComputeSectorSetPortalAction(1, 0), SectorSetPortalAction::kNone);
	EXPECT_EQ(ComputeSectorSetPortalAction(2, 0), SectorSetPortalAction::kNone);
	EXPECT_EQ(ComputeSectorSetPortalAction(5, 0), SectorSetPortalAction::kNone);
	EXPECT_EQ(ComputeSectorSetPortalAction(7, 0), SectorSetPortalAction::kNone);
}

TEST(PortalsCompute, StackPlanes)
{
	EXPECT_TRUE(ComputeStackPlaneValid(0, false));
	EXPECT_TRUE(ComputeStackPlaneValid(1, true));
	EXPECT_TRUE(ComputeStackPlaneValid(2, false));
	EXPECT_FALSE(ComputeStackPlaneValid(2, true));
	EXPECT_FALSE(ComputeStackPlaneValid(-1, false));
	EXPECT_FALSE(ComputeStackPlaneValid(3, false));
}

TEST(PortalsCompute, StackReferenceMatchesEveryArg)
{
	const int ref[4] = { 7, 0, 1, 1 };
	EXPECT_TRUE(ComputeIsStackReference(kSectorSetPortal, ref, 7, 0, 1));
	EXPECT_FALSE(ComputeIsStackReference(kLineSetPortal, ref, 7, 0, 1));
	EXPECT_FALSE(ComputeIsStackReference(kSectorSetPortal, ref, 8, 0, 1));
	EXPECT_FALSE(ComputeIsStackReference(kSectorSetPortal, ref, 7, 6, 1));
	EXPECT_FALSE(ComputeIsStackReference(kSectorSetPortal, ref, 7, 0, 0));
	const int anchor[4] = { 7, 0, 1, 0 };
	EXPECT_FALSE(ComputeIsStackReference(kSectorSetPortal, anchor, 7, 0, 1));
}

TEST(PortalsCompute, SharedViewpointsLookThroughTheirLastPairing)
{
	// [Doruk-Aksoy] Two lower points on one upper (7) and a lone pair (9): both 7s end on the second, as stackwalls' annex does in UZDoom.
	const std::vector<uintptr_t> views = { 7, 9, 7 };
	EXPECT_EQ(ComputeLastStackMate(views), (std::vector<size_t>{ 2, 1, 2 }));
	EXPECT_TRUE(ComputeLastStackMate({}).empty());
}

TEST(PortalsCompute, CopiesNameThePlaneOrBoth)
{
	const int floorCopy[4] = { 0, 1, 0, 9 };
	EXPECT_TRUE(ComputeCopiesPortal(kSectorSetPortal, floorCopy, 9, 0));
	EXPECT_FALSE(ComputeCopiesPortal(kSectorSetPortal, floorCopy, 9, 1));
	EXPECT_FALSE(ComputeCopiesPortal(kSectorSetPortal, floorCopy, 8, 0));
	EXPECT_FALSE(ComputeCopiesPortal(0, floorCopy, 9, 0));
	const int anyCopy[4] = { 0, 1, 3, 9 };
	EXPECT_TRUE(ComputeCopiesPortal(kSectorSetPortal, anyCopy, 9, 1));
	EXPECT_TRUE(ComputeCopiesPortal(kSectorSetPortal, anyCopy, 9, 2));
	const int notACopy[4] = { 0, 0, 0, 9 };
	EXPECT_FALSE(ComputeCopiesPortal(kSectorSetPortal, notACopy, 9, 0));
}

TEST(PortalsCompute, CopiesToLines)
{
	const int toLine[4] = { 0, 5, 0, 9 };
	EXPECT_TRUE(ComputeCopiesPortalToLine(kSectorSetPortal, toLine, 9));
	EXPECT_FALSE(ComputeCopiesPortalToLine(kSectorSetPortal, toLine, 8));
	EXPECT_FALSE(ComputeCopiesPortalToLine(0, toLine, 9));
	const int toPlane[4] = { 0, 1, 0, 9 };
	EXPECT_FALSE(ComputeCopiesPortalToLine(kSectorSetPortal, toPlane, 9));
}

TEST(PortalsCompute, OnlyASkyboxGivesWay)
{
	EXPECT_TRUE(ComputePortalReplaces(kPortsSkyViewpoint));
	EXPECT_FALSE(ComputePortalReplaces(kPortsStackedSectorThing));
	EXPECT_FALSE(ComputePortalReplaces(kPortsPortal));
	EXPECT_FALSE(ComputePortalReplaces(kPortsHorizon));
}

// ---- skybox slots -----------------------------------------------------------------

TEST(PortalsCompute, SkyCamCompatShowsOnAnyFlat)
{
	EXPECT_EQ(ComputeSkyboxPortalFlags(true), 0);
	EXPECT_EQ(ComputeSkyboxPortalFlags(false), kPortsfSkyFlatOnly);
}

TEST(PortalsCompute, ASkyboxFindsItsOwnSlot)
{
	const SkyboxEntry entries[4] = {
		{ kPortsSkyViewpoint, true, false },
		{ kPortsSkyViewpoint, false, false },
		{ kPortsPortal, false, false },
		{ kPortsSkyViewpoint, true, true },
	};
	EXPECT_EQ(ComputeSkyboxSlot(entries, 4), 3);
}

TEST(PortalsCompute, TheDefaultSkyboxIsSlotZero)
{
	const SkyboxEntry entries[2] = {
		{ kPortsSkyViewpoint, true, true },
		{ kPortsSkyViewpoint, false, false },
	};
	EXPECT_EQ(ComputeSkyboxSlot(entries, 2), 0);
}

TEST(PortalsCompute, AnEmptiedSkyboxSlotIsReused)
{
	// [Doruk-Aksoy] Slot 1, the plain sky, holds no skybox too, and is never handed out; nor is a stack, which holds none either.
	const SkyboxEntry entries[5] = {
		{ kPortsSkyViewpoint, false, false },
		{ kPortsSkyViewpoint, false, false },
		{ kPortsStackedSectorThing, false, false },
		{ kPortsSkyViewpoint, true, false },
		{ kPortsSkyViewpoint, false, false },
	};
	EXPECT_EQ(ComputeSkyboxSlot(entries, 5), 4);
}

TEST(PortalsCompute, ANewSkyboxIsAdded)
{
	const SkyboxEntry entries[3] = {
		{ kPortsSkyViewpoint, true, false },
		{ kPortsSkyViewpoint, false, false },
		{ kPortsSkyViewpoint, true, false },
	};
	EXPECT_EQ(ComputeSkyboxSlot(entries, 3), -1);
	EXPECT_EQ(ComputeSkyboxSlot(entries, 0), -1);
}

TEST(PortalsCompute, APlaneShowsWhatItsPointerAndBitDid)
{
	const SkyboxPlaneShown standard = ComputeSkyboxPlaneShown(kDefaultSkyboxSlot, kPortsSkyViewpoint, true);
	EXPECT_FALSE(standard.own);
	EXPECT_FALSE(standard.plain);
	const SkyboxPlaneShown plain = ComputeSkyboxPlaneShown(kPlainSkySlot, kPortsSkyViewpoint, false);
	EXPECT_FALSE(plain.own);
	EXPECT_TRUE(plain.plain);
	const SkyboxPlaneShown own = ComputeSkyboxPlaneShown(4, kPortsSkyViewpoint, true);
	EXPECT_TRUE(own.own);
	EXPECT_FALSE(own.plain);
	const SkyboxPlaneShown emptied = ComputeSkyboxPlaneShown(4, kPortsSkyViewpoint, false);
	EXPECT_FALSE(emptied.own);
	EXPECT_TRUE(emptied.plain);
	// [Doruk-Aksoy] A stack is neither, as a stack point's wire id was 0 and set no bit.
	const SkyboxPlaneShown stack = ComputeSkyboxPlaneShown(4, kPortsStackedSectorThing, false);
	EXPECT_FALSE(stack.own);
	EXPECT_FALSE(stack.plain);
}

TEST(PortalsCompute, OldSavesSkyboxPointers)
{
	EXPECT_EQ(ComputeLegacySkyboxSlot(LegacySkybox::kNone, false, 9), (int)kDefaultSkyboxSlot);
	EXPECT_EQ(ComputeLegacySkyboxSlot(LegacySkybox::kNone, true, 9), (int)kPlainSkySlot);
	EXPECT_EQ(ComputeLegacySkyboxSlot(LegacySkybox::kStackPoint, false, 9), 9);
	EXPECT_EQ(ComputeLegacySkyboxSlot(LegacySkybox::kSkybox, true, 9), -1);
}

// ---- UDMF keys --------------------------------------------------------------------

TEST(PortalsCompute, UdmfPlaneFlags)
{
	EXPECT_EQ(ComputeUdmfPortalPlaneFlag("norender"), kPlanefNoRender);
	EXPECT_EQ(ComputeUdmfPortalPlaneFlag("NoPass"), kPlanefNoPass);
	EXPECT_EQ(ComputeUdmfPortalPlaneFlag("blocksound"), kPlanefBlockSound);
	EXPECT_EQ(ComputeUdmfPortalPlaneFlag("DISABLED"), kPlanefDisabled);
	EXPECT_EQ(ComputeUdmfPortalPlaneFlag("alpha"), 0);
	EXPECT_EQ(ComputeUdmfPortalPlaneFlag("nopas"), 0);
	EXPECT_EQ(ComputeUdmfPortalPlaneFlag("nopassx"), 0);
	EXPECT_EQ(ComputeUdmfPortalPlaneFlag(""), 0);
}

TEST(PortalsCompute, PlaneFlagsSitPastOurs)
{
	// [Doruk-Aksoy] Ours: ABSLIGHTING 1, BLOCKED 2, ADDITIVE 4, SPRINGPAD 8.
	EXPECT_EQ(kPlanefNoRender & 15, 0);
	EXPECT_EQ(kPlanefNoRender | kPlanefNoPass | kPlanefBlockSound | kPlanefDisabled | kPlanefObstructed | kPlanefLinked, 16 + 32 + 64 + 128 + 256 + 512);
}

TEST(PortalsCompute, UdmfOverlayType)
{
	EXPECT_EQ(ComputeUdmfPortalOverlayAdditive("additive"), 1);
	EXPECT_EQ(ComputeUdmfPortalOverlayAdditive("Translucent"), 0);
	EXPECT_EQ(ComputeUdmfPortalOverlayAdditive("opaque"), -1);
}

// ---- world.portals rows -----------------------------------------------------------

TEST(PortalsCompute, SectorPortalRow)
{
	SectorPortalRow r;
	r.index = 2;
	r.type = kPortsPortal;
	r.plane = 1;
	r.origin = 4;
	r.destination = 9;
	r.dx = 1024;
	r.dy = -0.5;
	EXPECT_EQ(ComputeSectorPortalJson(r), "{\"index\":2,\"type\":2,\"flags\":0,\"plane\":1,\"origin\":4,\"destination\":9,\"dx\":1024.0000,\"dy\":-0.5000,\"planez\":0.0000,\"skybox\":null}");
	r.skybox = "{\"class\":\"SkyViewpoint\",\"tid\":3}";
	EXPECT_NE(ComputeSectorPortalJson(r).find(",\"skybox\":{\"class\":\"SkyViewpoint\",\"tid\":3}}"), std::string::npos);
}

TEST(PortalsCompute, LinePortalRow)
{
	LinePortalRow r;
	r.index = 1;
	r.origin = 10;
	r.destination = 20;
	r.flags = kPortfVisible;
	r.defFlags = kPortfVisible;
	r.angle = 90;
	EXPECT_EQ(ComputeLinePortalJson(r), "{\"index\":1,\"origin\":10,\"destination\":20,\"type\":0,\"flags\":1,\"defflags\":1,\"align\":0,\"dx\":0.0000,\"dy\":0.0000,\"angle\":90.0000}");
}

TEST(PortalsCompute, SectorPlanesAndLinePortals)
{
	const unsigned slots[2] = { 0, 3 };
	const int flags[2] = { kPlanefNoPass, 0 };
	EXPECT_EQ(ComputeSectorPlanesJson(5, slots, flags), "{\"index\":5,\"floor\":0,\"ceiling\":3,\"floorflags\":32,\"ceilingflags\":0}");
	EXPECT_EQ(ComputeLinePortalsJson(7, UINT_MAX, 2), "{\"index\":7,\"portal\":-1,\"transferred\":2}");
	EXPECT_EQ(ComputeLinePortalsJson(7, 0, UINT_MAX), "{\"index\":7,\"portal\":0,\"transferred\":-1}");
}

// ---- copy to wall ---------------------------------------------------------------

TEST(PortalsCompute, OnlyAOneSidedWallWithACopyShowsThePortal)
{
	EXPECT_TRUE(ComputeWallShowsPortal(true, 0, 3));
	EXPECT_TRUE(ComputeWallShowsPortal(true, 0, kPlainSkySlot));
	EXPECT_FALSE(ComputeWallShowsPortal(false, 0, 3));
	EXPECT_FALSE(ComputeWallShowsPortal(true, 0, kNoPortalSlot));
	EXPECT_FALSE(ComputeWallShowsPortal(true, kLineHorizon, 3));
}

TEST(PortalsCompute, OnlyALinePortalsFrontShowsItsFarSideAndNeverAHorizon)
{
	EXPECT_TRUE(ComputeWallShowsLinePortal(0, true, 0));
	EXPECT_TRUE(ComputeWallShowsLinePortal(156, true, 12));
	EXPECT_FALSE(ComputeWallShowsLinePortal(156, true, -1));
	EXPECT_FALSE(ComputeWallShowsLinePortal(156, false, 12));
	EXPECT_FALSE(ComputeWallShowsLinePortal(kLineHorizon, true, 12));
}

TEST(PortalsCompute, OnlyALevelOneSidedWindowTakesTheFarSectorAsItsBack)
{
	EXPECT_TRUE(ComputeWindowTakesFarSector(false, false, false));
	EXPECT_FALSE(ComputeWindowTakesFarSector(true, false, false));
	EXPECT_FALSE(ComputeWindowTakesFarSector(false, true, false));
	EXPECT_FALSE(ComputeWindowTakesFarSector(false, false, true));
}

TEST(PortalsCompute, ACopiedWallShowsAViewpointsSkyboxElseThePlainSky)
{
	EXPECT_EQ(ComputeCopiedWallSkybox(kPortsSkyViewpoint, 4), 4);
	EXPECT_EQ(ComputeCopiedWallSkybox(kPortsSkyViewpoint, -1), -1);
	EXPECT_EQ(ComputeCopiedWallSkybox(kPortsPortal, 4), -1);
	EXPECT_EQ(ComputeCopiedWallSkybox(kPortsHorizon, -1), -1);
}

TEST(PortalsCompute, AnEEPlaneOrHorizonSlotWithAnOriginIsDrawnAsAHorizon)
{
	EXPECT_EQ(ComputePortalHorizonKind(kPortsHorizon, 3), PortalHorizonKind::kAtHeight);
	EXPECT_EQ(ComputePortalHorizonKind(kPortsPlane, 0), PortalHorizonKind::kFromEye);
	EXPECT_EQ(ComputePortalHorizonKind(kPortsPlane, -1), PortalHorizonKind::kNone);
	EXPECT_EQ(ComputePortalHorizonKind(kPortsSkyViewpoint, 3), PortalHorizonKind::kNone);
	EXPECT_EQ(ComputePortalHorizonKind(kPortsPortal, 3), PortalHorizonKind::kNone);
}
