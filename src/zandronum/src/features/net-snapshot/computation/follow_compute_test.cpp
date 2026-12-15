// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "follow_compute.h"
#include <gtest/gtest.h>

using namespace zx::netsnapshot;

// [Doruk-Aksoy] Seen by netacsqueries at legacy suppression 2: a client's blockmap search found each barrel twice, its solid mirror and the legacy copy.
TEST(SnapshotFollow, AMirrorBesideAHiddenLegacyCopyStaysOutOfTheBlockmap)
{
	EXPECT_FALSE(ComputeMirrorMayCollide(true));
}

// [Doruk-Aksoy] At level 3 the mirror is all the client has, so it blocks the player as before.
TEST(SnapshotFollow, AMirrorWithNoLegacyCopyMayCollide)
{
	EXPECT_TRUE(ComputeMirrorMayCollide(false));
}

// [Kaori-Chani] At level 3 a mirror is the actor, so it is in the blockmap as its class is, where
// traces find it, and blocks only in the band.
TEST(SnapshotFollow, AStandingMirrorIsLinkedAsItsClassIs)
{
	EXPECT_TRUE(ComputeMirrorLinked(true, true, false));
	EXPECT_FALSE(ComputeMirrorLinked(true, false, false));
	EXPECT_FALSE(ComputeMirrorLinked(true, false, true));
}

// [Kaori-Chani] Below level 3 the hidden legacy copy is the one in the blockmap.
TEST(SnapshotFollow, AMirrorBesideALegacyCopyIsLinkedOnlyWhileSolid)
{
	EXPECT_FALSE(ComputeMirrorLinked(false, true, false));
	EXPECT_TRUE(ComputeMirrorLinked(false, true, true));
}

// [Kaori-Chani] A client script's removal hides a present ghost's mirror until the entity leaves
// or a new one takes the id; a re-sent enter for the same entity keeps it hidden.
TEST(SnapshotFollow, AScriptsRemovalHidesAMirrorUntilItsEntityLeaves)
{
	EXPECT_TRUE(ComputeMirrorHidden(false, SNAPHIDE_REMOVED_BY_SCRIPT, true));
	EXPECT_FALSE(ComputeMirrorHidden(false, SNAPHIDE_REMOVED_BY_SCRIPT, false))
		<< "no ghost, nothing to hide";
	EXPECT_TRUE(ComputeMirrorHidden(true, SNAPHIDE_REMOVED_BY_SCRIPT, true));
	EXPECT_TRUE(ComputeMirrorHidden(true, SNAPHIDE_ENTERED, true)) << "a re-sent enter";
	EXPECT_FALSE(ComputeMirrorHidden(true, SNAPHIDE_LEFT, true));
	EXPECT_FALSE(ComputeMirrorHidden(true, SNAPHIDE_ENTERED, false)) << "a new occupant";
	EXPECT_FALSE(ComputeMirrorHidden(false, SNAPHIDE_ENTERED, false));
	EXPECT_FALSE(ComputeMirrorHidden(false, SNAPHIDE_LEFT, true));
	EXPECT_TRUE(ComputeMirrorHidden(true, (SnapHideEvent)99, true)) << "an unknown event keeps it";
}

// [Kaori-Chani] MF_FRIENDLY at level 3 follows the wire's bit both ways; below it, where the server
// carries none, the mirror keeps its class's own, friendly or not.
TEST(SnapshotFollow, AMirrorTakesACarriedFlagOnlyWhereTheServerCarriesIt)
{
	const uint32_t friendly = 0x20000, other = 0x4;
	EXPECT_EQ(other | friendly, ComputeMirrorCarriedFlag(other, friendly, true, true));
	EXPECT_EQ(other, ComputeMirrorCarriedFlag(other | friendly, friendly, true, false));
	EXPECT_EQ(other | friendly, ComputeMirrorCarriedFlag(other | friendly, friendly, false, false))
		<< "a friendly class's default below level 3";
	EXPECT_EQ(other, ComputeMirrorCarriedFlag(other, friendly, false, true));
}

// [Kaori-Chani] A corpse on the wire is neither shootable nor solid, so a hitscan passes it as the
// server's does; alive again, it takes its class's bits back.
TEST(SnapshotFollow, ACorpseMirrorLosesItsLifeBitsAndARaisedOneTakesThemBack)
{
	const uint32_t shootable = 0x4, solid = 0x2, other = 0x8000, life = shootable | solid;
	EXPECT_EQ(other, ComputeMirrorLifeFlags(other | life, life, life, true));
	EXPECT_EQ(other | life, ComputeMirrorLifeFlags(other, life, life, false));
	EXPECT_EQ(other | shootable, ComputeMirrorLifeFlags(other | solid, shootable, life, false));
}

// [Kaori-Chani] netmonsterstairs: a walker wider than a step stands on the step its box covers,
// above the floor under its centre, and only that one takes the box scan; a flier never does.
TEST(SnapshotFollow, OnlyAWalkerAboveItsCentreFloorScansItsBox)
{
	const int64_t unit = 65536, floor = 64 * unit;
	EXPECT_TRUE(ComputeMirrorFloorScan(true, floor + 16 * unit, floor, unit));
	EXPECT_FALSE(ComputeMirrorFloorScan(true, floor, floor, unit));
	EXPECT_FALSE(ComputeMirrorFloorScan(true, floor + unit, floor, unit));
	EXPECT_FALSE(ComputeMirrorFloorScan(false, floor + 16 * unit, floor, unit));
}

// [Kaori-Chani] A missile action's aim on a mirror: aim mode 2, itself, a player and AAPTR_NULL
// need nothing, the target the mirror's, master, tracer and friend player are never carried.
TEST(SnapshotFollow, AMirrorsMissileAimNeedsItsTargetOrWhatIsNeverCarried)
{
	EXPECT_EQ(SNAP_AIM_UNKNOWN, ComputeAimNeed(false, 0, true, SNAP_AAPTR_TARGET));
	EXPECT_EQ(SNAP_AIM_NONE, ComputeAimNeed(true, 2, false, 0)) << "aim mode 2 needs no pointer";
	EXPECT_EQ(SNAP_AIM_UNKNOWN, ComputeAimNeed(true, 0, false, 0)) << "a computed pointer";
	EXPECT_EQ(SNAP_AIM_NONE, ComputeAimNeed(true, 0, true, 0)) << "AAPTR_DEFAULT, itself";
	EXPECT_EQ(SNAP_AIM_NONE, ComputeAimNeed(true, 1, true, SNAP_AAPTR_NULL));
	EXPECT_EQ(SNAP_AIM_NONE, ComputeAimNeed(true, 0, true, 0x40)) << "AAPTR_PLAYER1";
	EXPECT_EQ(SNAP_AIM_NONE, ComputeAimNeed(true, 0, true, 0x2000)) << "AAPTR_PLAYER8";
	EXPECT_EQ(SNAP_AIM_TARGET, ComputeAimNeed(true, 0, true, SNAP_AAPTR_TARGET));
	EXPECT_EQ(SNAP_AIM_TARGET, ComputeAimNeed(true, 1, true, SNAP_AAPTR_TARGET));
	EXPECT_EQ(SNAP_AIM_NEVER, ComputeAimNeed(true, 0, true, SNAP_AAPTR_MASTER));
	EXPECT_EQ(SNAP_AIM_NEVER, ComputeAimNeed(true, 0, true, SNAP_AAPTR_TRACER));
	EXPECT_EQ(SNAP_AIM_NEVER, ComputeAimNeed(true, 0, true, SNAP_AAPTR_FRIENDPLAYER));
	EXPECT_EQ(SNAP_AIM_UNKNOWN, ComputeAimNeed(true, 0, true, 0x8000)) << "AAPTR_GET_LINETARGET";
	const int combined = SNAP_AAPTR_TARGET | SNAP_AAPTR_TRACER;
	EXPECT_EQ(SNAP_AIM_UNKNOWN, ComputeAimNeed(true, 0, true, combined)) << "a combined pointer";
	EXPECT_EQ(SNAP_AIM_UNKNOWN, ComputeAimNeed(true, 0, true, SNAP_AAPTR_NULL | 0x40));
}

// [Doruk-Aksoy] A { } block's missile calls together need the most any one of them needs.
TEST(SnapshotFollow, ABlocksMissileCallsNeedTheMostAnyOneNeeds)
{
	EXPECT_EQ(SNAP_AIM_NONE, ComputeCombinedAimNeed(SNAP_AIM_NONE, SNAP_AIM_NONE));
	EXPECT_EQ(SNAP_AIM_TARGET, ComputeCombinedAimNeed(SNAP_AIM_NONE, SNAP_AIM_TARGET));
	EXPECT_EQ(SNAP_AIM_TARGET, ComputeCombinedAimNeed(SNAP_AIM_TARGET, SNAP_AIM_NONE));
	EXPECT_EQ(SNAP_AIM_NEVER, ComputeCombinedAimNeed(SNAP_AIM_TARGET, SNAP_AIM_NEVER));
	EXPECT_EQ(SNAP_AIM_UNKNOWN, ComputeCombinedAimNeed(SNAP_AIM_UNKNOWN, SNAP_AIM_NEVER));
}

// [Kaori-Chani] A mirror missile whose target is gone aims its trail back along its velocity, a
// reach away, so the trail leaves it as it would toward the shooter behind it.
TEST(SnapshotFollow, ATrailWithItsTargetGoneAimsBackAlongTheMissile)
{
	const SnapTrailAim a = ComputeTrailFallback(true, true, SNAP_AIM_TARGET, false, 3, -4, 0, 500);
	EXPECT_TRUE(a.use);
	EXPECT_EQ(-300, a.dx);
	EXPECT_EQ(400, a.dy);
	EXPECT_EQ(0, a.dz);
	const SnapTrailAim up = ComputeTrailFallback(true, true, SNAP_AIM_TARGET, false, 0, 0, 7, 10);
	EXPECT_EQ(-10, up.dz) << "a rising missile aims down";
}

// [Kaori-Chani] Everything else keeps today's behaviour: a still missile, a target held, an aim
// at anything else, a caster that is no missile, and a spawn that is not a mirror's own action.
TEST(SnapshotFollow, ATrailFallsBackOnlyForAMovingMirrorMissileWithNoTarget)
{
	EXPECT_FALSE(ComputeTrailFallback(true, true, SNAP_AIM_TARGET, false, 0, 0, 0, 500).use);
	EXPECT_FALSE(ComputeTrailFallback(true, true, SNAP_AIM_TARGET, true, 3, 4, 0, 500).use);
	EXPECT_FALSE(ComputeTrailFallback(true, true, SNAP_AIM_NEVER, false, 3, 4, 0, 500).use);
	EXPECT_FALSE(ComputeTrailFallback(true, false, SNAP_AIM_TARGET, false, 3, 4, 0, 500).use);
	EXPECT_FALSE(ComputeTrailFallback(false, true, SNAP_AIM_TARGET, false, 3, 4, 0, 500).use);
}

// [Kaori-Chani] netmirrorworld part G at level 2: a mirror's missile spawned inside its shooter's
// hidden legacy copy passes it, and no other: another's copy, a shown one, or with +HITOWNER.
TEST(SnapshotFollow, AMirrorsMissilePassesOnlyItsShootersHiddenCopy)
{
	EXPECT_TRUE(ComputeMissilePassesCopy(true, true, true, false));
	EXPECT_FALSE(ComputeMissilePassesCopy(false, true, true, false)) << "a legacy missile";
	EXPECT_FALSE(ComputeMissilePassesCopy(true, false, true, false)) << "a copy that is shown";
	EXPECT_FALSE(ComputeMissilePassesCopy(true, true, false, false)) << "another actor's copy";
	EXPECT_FALSE(ComputeMissilePassesCopy(true, true, true, true)) << "+HITOWNER hits its owner";
}

// [Doruk-Aksoy] Seen 2026-11-28 by morphskin: an observer's mirror of a morphed player kept the class it was made with, so a new class on the wire makes it again.
TEST(SnapshotFollow, AMirrorIsMadeAgainOnlyWhenTheWiresKnownClassDiffers)
{
	EXPECT_TRUE(ComputeRemakesMirror(true, 3, 7));
	EXPECT_FALSE(ComputeRemakesMirror(true, 7, 7));
	EXPECT_FALSE(ComputeRemakesMirror(false, 3, 7));
}

// [Doruk-Aksoy] Seen 2026-11-26 at legacy suppression 2: KillThing is suppressed, so a client's legacy copy of a killed monster stayed alive for its scripts.
TEST(SnapshotFollow, ACorpseOnTheWireKillsALiveCopyAndALiveOneRaisesADeadCopy)
{
	EXPECT_EQ(kSnapLifeDied, ComputeLegacyLife(false, true));
	EXPECT_EQ(kSnapLifeRaised, ComputeLegacyLife(true, false));
}

// [Doruk-Aksoy] Agreeing with the wire already, the copy is left alone.
TEST(SnapshotFollow, ACopyThatAgreesWithTheWireIsLeftAlone)
{
	EXPECT_EQ(kSnapLifeSame, ComputeLegacyLife(false, false));
	EXPECT_EQ(kSnapLifeSame, ComputeLegacyLife(true, true));
}

// [Doruk-Aksoy] A wounded monster's last health would read as alive, so a death takes it to 0; health already at or under 0 stays.
TEST(SnapshotFollow, ADeadCopyReadsNoHealthAndKeepsHealthAlreadyGone)
{
	EXPECT_EQ(0, ComputeLegacyDeathHealth(35));
	EXPECT_EQ(0, ComputeLegacyDeathHealth(0));
	EXPECT_EQ(-20, ComputeLegacyDeathHealth(-20));
}

// [Doruk-Aksoy] Seen in netbroadcast at legacy suppression 2: an exploded rocket's copy outlived the server's for good, since a client never explodes a server's missile itself.
TEST(SnapshotFollow, ACopyWhoseActorTheServerRemovedIsDestroyed)
{
	EXPECT_TRUE(ComputeLeaveDestroysLegacy(false));
}

// [Doruk-Aksoy] A pickup also leaves the wire, and the legacy pickup commands still need the item.
TEST(SnapshotFollow, InventoryIsLeftToThePickupCommands)
{
	EXPECT_FALSE(ComputeLeaveDestroysLegacy(true));
}

// [Doruk-Aksoy] A death sets the corpse bit and clears what dying clears, leaving every other bit as it was.
TEST(SnapshotFollow, DeathSetsTheCorpseBitAndClearsOnlyWhatDyingClears)
{
	const uint32_t corpse = 0x100000, shootable = 0x4, solid = 0x2, other = 0x8000;
	EXPECT_EQ(other | corpse, ComputeLegacyDeathFlags(other | shootable | solid, corpse, shootable | solid));
}

// [Doruk-Aksoy] A raise clears the corpse bit and restores the cleared bits as the class has them, so a class that was never solid stays so.
TEST(SnapshotFollow, ARaiseRestoresOnlyTheClearedBitsTheClassHas)
{
	const uint32_t corpse = 0x100000, shootable = 0x4, solid = 0x2, other = 0x8000;
	EXPECT_EQ(other | shootable | solid, ComputeLegacyRaisedFlags(other | corpse, shootable | solid | other, corpse, shootable | solid));
	EXPECT_EQ(other | shootable, ComputeLegacyRaisedFlags(other | corpse, shootable, corpse, shootable | solid));
}

// [Kaori-Chani] Seen 2026-12-04 at level 3: an observer's legacy pawn of a walking player stood
// still while its mirror walked, so the observer's step code heard no steps.
TEST(SnapshotFollow, APlayerIsReadThroughItsMirrorAtLevel3Alone)
{
	EXPECT_TRUE(ComputeReadsPlayerMirror(3, 3, true));
	EXPECT_FALSE(ComputeReadsPlayerMirror(3, 3, false));
	EXPECT_FALSE(ComputeReadsPlayerMirror(2, 3, true));
	EXPECT_FALSE(ComputeReadsPlayerMirror(0, 3, true));
}

// [Doruk-Aksoy] Seen 2026-11-27 at level 2: A_ChangeFlag("XFLIP") reached the hidden legacy copy, and the mirror a client draws kept the class's render flags.
TEST(SnapshotFollow, AMirrorTakesItsCopysRenderBitsButTheKeptOnes)
{
	const uint32_t invisible = 0x8000, xflip = 0x1, yflip = 0x2;
	EXPECT_EQ(xflip, ComputeMirrorRenderWord(0, xflip, invisible));
	EXPECT_EQ(xflip | invisible, ComputeMirrorRenderWord(invisible, xflip, invisible));
	EXPECT_EQ(0u, ComputeMirrorRenderWord(yflip, invisible, invisible));
	EXPECT_EQ(yflip, ComputeMirrorRenderWord(xflip, yflip, 0));
	// [Kaori-Chani] With RF_FULLBRIGHT kept too, the mirror's bright bit outlasts its copy's.
	const uint32_t bright = 0x10;
	EXPECT_EQ(xflip | bright, ComputeMirrorRenderWord(bright, xflip, invisible | bright));
	EXPECT_EQ(yflip, ComputeMirrorRenderWord(0, bright | invisible | yflip, invisible | bright));
}

// [Doruk-Aksoy] Seen 2026-12-14 in DnD at level 3: an orb at alpha 0 that a client script showed to its owner went back to 0 the next tic.
TEST(SnapshotFollow, AMirrorKeepsAClientScriptsLookUntilTheServersChanges)
{
	const SnapMirrorLooks hidden = { 0, 1, 0 };
	EXPECT_EQ(kSnapTakeTranslation | kSnapTakeStyle | kSnapTakeAlpha, ComputeMirrorLooksToTake(false, hidden, hidden));
	EXPECT_EQ(0u, ComputeMirrorLooksToTake(true, hidden, hidden));
	const SnapMirrorLooks shown = { 0, 1, 0x10000 }, styled = { 0, 2, 0 }, dyed = { 0x30005, 1, 0 };
	EXPECT_EQ(kSnapTakeAlpha, ComputeMirrorLooksToTake(true, hidden, shown));
	EXPECT_EQ(kSnapTakeStyle, ComputeMirrorLooksToTake(true, hidden, styled));
	EXPECT_EQ(kSnapTakeTranslation, ComputeMirrorLooksToTake(true, hidden, dyed));
	const SnapMirrorLooks all = { 0x30005, 2, 0x10000 };
	EXPECT_EQ(kSnapTakeTranslation | kSnapTakeStyle | kSnapTakeAlpha, ComputeMirrorLooksToTake(true, hidden, all));
}
