// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

// [MGOOOOOO] Tests for a sticky missile's rules: what an impact struck, whether it sticks, what carries it, and where it is each tic.
#include "gtest/gtest.h"
#include "features/sticky/computation/sticky_compute.h"

#include <climits>
#include <cmath>
#include <map>

namespace
{
using namespace zx::sticky;

const double kTol = 1e-9;
const double kPi = 3.14159265358979323846;

Vec V(double x, double y, double z)
{
	Vec v;
	v.x = x;
	v.y = y;
	v.z = z;
	return v;
}

void ExpectVec(const Vec &a, double x, double y, double z)
{
	EXPECT_NEAR(a.x, x, kTol);
	EXPECT_NEAR(a.y, y, kTol);
	EXPECT_NEAR(a.z, z, kTol);
}

Impact InMover()
{
	Impact i;
	i.inMover = true;
	return i;
}

StickAsk Ask(int stuckTo, int surfaces)
{
	StickAsk a;
	a.stuckTo = stuckTo;
	a.surfaces = surfaces;
	return a;
}
} // namespace

TEST(StickySurface, EachStuckToNamesItsFlagsBit)
{
	EXPECT_EQ(ComputeSurfaceOf(STUCK_Actor), SURF_Actor);
	EXPECT_EQ(ComputeSurfaceOf(STUCK_Wall), SURF_Wall);
	EXPECT_EQ(ComputeSurfaceOf(STUCK_Floor), SURF_Floor);
	EXPECT_EQ(ComputeSurfaceOf(STUCK_Ceiling), SURF_Ceiling);
	EXPECT_EQ(ComputeSurfaceOf(STUCK_None), SURF_None);
	EXPECT_EQ(ComputeSurfaceOf(99), SURF_None);
}

TEST(StickyImpact, AnExplosionItsMovementDidNotRaiseIsNoImpact)
{
	// [MGOOOOOO] A timer or A_Die on a missile resting on the floor, with an actor and a line handed even, never sticks.
	Impact i;
	i.hasActor = true;
	i.hasLine = true;
	i.onFloor = true;
	EXPECT_EQ(ComputeImpactStuckTo(i), STUCK_None);
}

TEST(StickyImpact, AnActorStruckGoesBeforeALine)
{
	Impact i = InMover();
	i.hasActor = true;
	i.hasLine = true;
	EXPECT_EQ(ComputeImpactStuckTo(i), STUCK_Actor);
}

TEST(StickyImpact, ALineStruckIsAWall)
{
	Impact i = InMover();
	i.hasLine = true;
	i.onFloor = true;
	EXPECT_EQ(ComputeImpactStuckTo(i), STUCK_Wall);
}

TEST(StickyImpact, TheFloorItFallsOrSlidesIntoIsAFloor)
{
	Impact i = InMover();
	i.onFloor = true;
	i.velz = -3;
	EXPECT_EQ(ComputeImpactStuckTo(i), STUCK_Floor);
	i.velz = 0;
	EXPECT_EQ(ComputeImpactStuckTo(i), STUCK_Floor);
}

TEST(StickyImpact, TheCeilingItRisesIntoIsACeiling)
{
	Impact i = InMover();
	i.onCeiling = true;
	i.velz = 2;
	EXPECT_EQ(ComputeImpactStuckTo(i), STUCK_Ceiling);
	i.velz = 0;
	EXPECT_EQ(ComputeImpactStuckTo(i), STUCK_Ceiling);
}

TEST(StickyImpact, AFloorItRisesFromAndACeilingItFallsFromAreWalls)
{
	// [MGOOOOOO] Touching a plane it moves away from, something else stopped it: a step or a 3D floor's side.
	Impact i = InMover();
	i.onFloor = true;
	i.velz = 2;
	EXPECT_EQ(ComputeImpactStuckTo(i), STUCK_Wall);
	i.onFloor = false;
	i.onCeiling = true;
	i.velz = -2;
	EXPECT_EQ(ComputeImpactStuckTo(i), STUCK_Wall);
}

TEST(StickyImpact, GeometryWithNoLineOrPlaneIsAWall)
{
	EXPECT_EQ(ComputeImpactStuckTo(InMover()), STUCK_Wall);
}

TEST(StickyAllowed, ASurfaceItsFlagsAllowSticks)
{
	EXPECT_TRUE(ComputeStickAllowed(Ask(STUCK_Wall, SURF_Wall)));
	EXPECT_TRUE(ComputeStickAllowed(Ask(STUCK_Floor, SURF_All)));
	EXPECT_TRUE(ComputeStickAllowed(Ask(STUCK_Actor, SURF_Actor)));
}

TEST(StickyAllowed, ASurfaceItsFlagsLeaveOutExplodes)
{
	EXPECT_FALSE(ComputeStickAllowed(Ask(STUCK_Floor, SURF_Wall | SURF_Actor)));
	EXPECT_FALSE(ComputeStickAllowed(Ask(STUCK_Actor, SURF_Wall | SURF_Floor | SURF_Ceiling)));
	EXPECT_FALSE(ComputeStickAllowed(Ask(STUCK_None, SURF_All)));
}

TEST(StickyAllowed, AStuckOneOrOneDyingInsideABurrowNeverSticksAgain)
{
	StickAsk a = Ask(STUCK_Wall, SURF_All);
	a.alreadyStuck = true;
	EXPECT_FALSE(ComputeStickAllowed(a));
	a.alreadyStuck = false;
	a.diesInside = true;
	EXPECT_FALSE(ComputeStickAllowed(a));
}

// [MGOOOOOO] A missile its spawn already destroyed (on a horizon line) sticks to nothing, so nothing keeps it once it is freed.
TEST(StickyAllowed, ADestroyedMissileNeverSticks)
{
	StickAsk a = Ask(STUCK_Wall, SURF_All);
	a.destroyed = true;
	EXPECT_FALSE(ComputeStickAllowed(a));
}

// [MGOOOOOO] Fired point-blank into a line it takes that line; told of one already, or stopped by its own floor or ceiling, it does not.
TEST(StickySpawnLine, OnlyWhenNoPlaneStoppedIt)
{
	EXPECT_TRUE(ComputeTakesSpawnLine(false, true, false, false));
	EXPECT_FALSE(ComputeTakesSpawnLine(true, true, false, false));
	EXPECT_FALSE(ComputeTakesSpawnLine(false, false, false, false));
	EXPECT_FALSE(ComputeTakesSpawnLine(false, true, true, false));
	EXPECT_FALSE(ComputeTakesSpawnLine(false, true, false, true));
}

TEST(StickyAllowed, AStickproofActorRefusesIt)
{
	StickAsk a = Ask(STUCK_Actor, SURF_All);
	a.hostProof = true;
	EXPECT_FALSE(ComputeStickAllowed(a));
}

TEST(StickyAllowed, EnemiesOnlyRefusesTheShootersAllies)
{
	StickAsk a = Ask(STUCK_Actor, SURF_All);
	a.hostIsAlly = true;
	EXPECT_TRUE(ComputeStickAllowed(a));
	a.enemiesOnly = true;
	EXPECT_FALSE(ComputeStickAllowed(a));
	a.hostIsAlly = false;
	EXPECT_TRUE(ComputeStickAllowed(a));
}

TEST(StickyAllowed, ProofAndAlliesConcernActorsAlone)
{
	StickAsk a = Ask(STUCK_Wall, SURF_All);
	a.hostProof = true;
	a.enemiesOnly = true;
	a.hostIsAlly = true;
	EXPECT_TRUE(ComputeStickAllowed(a));
}

TEST(StickyAlly, ItselfATeammateOrAFriendIsAnAlly)
{
	AllyAsk a;
	a.same = true;
	EXPECT_TRUE(ComputeIsAlly(a));
	a = AllyAsk();
	a.shooterIsPlayer = a.hostIsPlayer = true;
	a.teammates = true;
	EXPECT_TRUE(ComputeIsAlly(a));
	a = AllyAsk();
	a.friends = true;
	a.shooterFriendly = a.hostFriendly = true;
	EXPECT_TRUE(ComputeIsAlly(a));
}

TEST(StickyAlly, TwoPlayersNotOnOneSideAreEnemies)
{
	AllyAsk a;
	a.shooterIsPlayer = a.hostIsPlayer = true;
	a.deathmatch = true;
	EXPECT_FALSE(ComputeIsAlly(a));
}

TEST(StickyAlly, MonstersAreAlliesOfMonsters)
{
	AllyAsk a;
	EXPECT_TRUE(ComputeIsAlly(a));
	// [MGOOOOOO] A friendly monster and a hostile one are not, unless the engine calls them friends.
	a.hostFriendly = true;
	EXPECT_FALSE(ComputeIsAlly(a));
	a.hostFriendly = false;
	a.shooterFriendly = true;
	EXPECT_FALSE(ComputeIsAlly(a));
}

TEST(StickyAlly, APlayerAndAHostileMonsterAreEnemies)
{
	AllyAsk a;
	a.shooterIsPlayer = true;
	EXPECT_FALSE(ComputeIsAlly(a));
	a.shooterIsPlayer = false;
	a.hostIsPlayer = true;
	EXPECT_FALSE(ComputeIsAlly(a));
}

TEST(StickyAlly, AFriendlyMonsterIsAPlayersAllyInCoopOrWhenItIsTheirs)
{
	AllyAsk a;
	a.shooterIsPlayer = true;
	a.hostFriendly = true;
	EXPECT_TRUE(ComputeIsAlly(a));
	a.deathmatch = true;
	EXPECT_FALSE(ComputeIsAlly(a));
	a.belongs = true;
	EXPECT_TRUE(ComputeIsAlly(a));
	// [MGOOOOOO] The same either way round: a friendly monster's missile striking a player.
	a = AllyAsk();
	a.hostIsPlayer = true;
	a.shooterFriendly = true;
	EXPECT_TRUE(ComputeIsAlly(a));
	a.deathmatch = true;
	EXPECT_FALSE(ComputeIsAlly(a));
}

TEST(StickyAlly, AFriendlyFlagOnAPlayerIsNotAFriendlyMonster)
{
	// [MGOOOOOO] Two players, one marked friendly, are allies by the engine's tests alone.
	AllyAsk a;
	a.shooterIsPlayer = a.hostIsPlayer = true;
	a.hostFriendly = a.shooterFriendly = true;
	EXPECT_FALSE(ComputeIsAlly(a));
}

TEST(StickyWallPart, AOneSidedWallHoldsStill)
{
	int slab = 7;
	EXPECT_EQ(ComputeWallPart(false, 10, 0, 0, {}, slab), PART_Static);
	EXPECT_EQ(slab, -1);
}

TEST(StickyWallPart, UnderTheFarFloorIsARiser)
{
	int slab = 0;
	EXPECT_EQ(ComputeWallPart(true, 20, 64, 128, {}, slab), PART_FarFloor);
	EXPECT_EQ(slab, -1);
}

TEST(StickyWallPart, OverTheFarCeilingIsALintel)
{
	// [MGOOOOOO] A shut door's ceiling sits at its floor, so anything on its face is over it.
	int slab = 0;
	EXPECT_EQ(ComputeWallPart(true, 40, 0, 0, {}, slab), PART_FarCeiling);
}

TEST(StickyWallPart, InsideTheFarOpeningASlabCarriesIt)
{
	int slab = -1;
	std::vector<Span> slabs(2);
	slabs[0].bottom = 100;
	slabs[0].top = 110;
	slabs[1].bottom = 30;
	slabs[1].top = 60;
	EXPECT_EQ(ComputeWallPart(true, 45, 0, 256, slabs, slab), PART_Slab);
	EXPECT_EQ(slab, 1);
	EXPECT_EQ(ComputeWallPart(true, 30, 0, 256, slabs, slab), PART_Slab);
	EXPECT_EQ(slab, 1);
	EXPECT_EQ(ComputeWallPart(true, 60, 0, 256, slabs, slab), PART_Slab);
	EXPECT_EQ(slab, 1);
}

TEST(StickyWallPart, InsideTheFarOpeningWithNoSlabThereHoldsStill)
{
	// [MGOOOOOO] A blocking line's middle, or a slab above and one below the point.
	int slab = 3;
	std::vector<Span> slabs(2);
	slabs[0].bottom = 100;
	slabs[0].top = 110;
	slabs[1].bottom = 0;
	slabs[1].top = 10;
	EXPECT_EQ(ComputeWallPart(true, 50, 0, 256, slabs, slab), PART_Static);
	EXPECT_EQ(slab, -1);
}

TEST(StickyOffset, WorldAlignedIsTheDifference)
{
	ExpectVec(ComputeStickOffset(V(110, 205, 33), V(100, 200, 0), 1.0, false), 10, 5, 33);
}

TEST(StickyOffset, TurningIsForwardLeftAndUpOfTheHost)
{
	// [MGOOOOOO] A host facing north (+y): a point north of it is forward, one west of it is to its left.
	ExpectVec(ComputeStickOffset(V(0, 10, 4), V(0, 0, 0), kPi / 2, true), 10, 0, 4);
	ExpectVec(ComputeStickOffset(V(-6, 0, 0), V(0, 0, 0), kPi / 2, true), 0, 6, 0);
}

TEST(StickyPlace, WorldAlignedAddsTheOffset)
{
	ExpectVec(ComputeStickPlace(V(100, 200, 8), 2.0, V(10, 5, 33), false), 110, 205, 41);
}

TEST(StickyPlace, TurningSwingsTheOffsetRoundWithTheHost)
{
	// [MGOOOOOO] Ten forward of a host facing east, then the host faces west.
	ExpectVec(ComputeStickPlace(V(0, 0, 0), 0, V(10, 0, 5), true), 10, 0, 5);
	ExpectVec(ComputeStickPlace(V(0, 0, 0), kPi, V(10, 0, 5), true), -10, 0, 5);
}

TEST(StickyPlace, IsTheOffsetsInverseAtAnyAngle)
{
	const Vec self = V(37.5, -12.25, 48), host = V(-3, 9, 16);
	for (double a = -3; a <= 3; a += 0.7)
	{
		for (int turns = 0; turns < 2; turns++)
		{
			const Vec o = ComputeStickOffset(self, host, a, turns != 0);
			ExpectVec(ComputeStickPlace(host, a, o, turns != 0), self.x, self.y, self.z);
		}
	}
}

TEST(StickyGivenOffset, WorldAlignedAndFixedIsKeptAsGiven)
{
	ExpectVec(ComputeGivenOffset(4, -5, 6, false, false, 1.0), 4, -5, 6);
}

TEST(StickyGivenOffset, RelativeAndTurningKeepsForwardWithYToTheLeft)
{
	// [MGOOOOOO] A_Warp's y is to the right, which the host's frame keeps as minus its left.
	ExpectVec(ComputeGivenOffset(4, 5, 6, true, true, 1.0), 4, -5, 6);
}

TEST(StickyGivenOffset, RelativeAndFixedTurnsIntoTheWorldAtTheHostsFacing)
{
	// [MGOOOOOO] Facing north, forward is +y and right is +x.
	ExpectVec(ComputeGivenOffset(4, 5, 6, true, false, kPi / 2), 5, 4, 6);
}

TEST(StickyGivenOffset, WorldAlignedButTurningIsKeptInTheHostsFrame)
{
	// [MGOOOOOO] Facing north, a point 4 east is 4 to the host's right, minus 4 to its left.
	ExpectVec(ComputeGivenOffset(4, 0, 6, false, true, kPi / 2), 0, -4, 6);
}

TEST(StickyAngle, KeepsItsOwnUnlessItTurns)
{
	EXPECT_EQ(ComputeStickAngle(100u, 5000u, 7u, false), 100u);
	EXPECT_EQ(ComputeStickAngle(100u, 5000u, 7u, true), 5007u);
	// [MGOOOOOO] BAM wraps as angles do.
	EXPECT_EQ(ComputeStickAngle(0u, 0xF0000000u, 0x20000000u, true), 0x10000000u);
}

TEST(StickyFaceAngle, AWallFacesOutTowardTheSideItStruckFrom)
{
	// [MGOOOOOO] A line running north: its front faces east, its back west.
	EXPECT_NEAR(ComputeFaceAngle(STUCK_Wall, 1.0, 0, 64, true, 0, 0), 0, kTol);
	EXPECT_NEAR(std::fabs(ComputeFaceAngle(STUCK_Wall, 1.0, 0, 64, false, 0, 0)), kPi, kTol);
	// [MGOOOOOO] One running east: its front faces south.
	EXPECT_NEAR(ComputeFaceAngle(STUCK_Wall, 1.0, 64, 0, true, 0, 0), -kPi / 2, kTol);
}

TEST(StickyFaceAngle, AnActorFacesAwayFromItsCentre)
{
	EXPECT_NEAR(ComputeFaceAngle(STUCK_Actor, 1.0, 0, 0, true, 0, -8), -kPi / 2, kTol);
	EXPECT_NEAR(ComputeFaceAngle(STUCK_Actor, 1.0, 0, 0, true, 8, 0), 0, kTol);
}

TEST(StickyFaceAngle, OtherwiseItKeepsItsOwn)
{
	EXPECT_NEAR(ComputeFaceAngle(STUCK_Floor, 1.25, 0, 64, true, 3, 3), 1.25, kTol);
	EXPECT_NEAR(ComputeFaceAngle(STUCK_Ceiling, 1.25, 0, 64, true, 3, 3), 1.25, kTol);
	// [MGOOOOOO] A line of no length, or an actor at the very centre, gives no way to face.
	EXPECT_NEAR(ComputeFaceAngle(STUCK_Wall, 1.25, 0, 0, true, 3, 3), 1.25, kTol);
	EXPECT_NEAR(ComputeFaceAngle(STUCK_Actor, 1.25, 0, 64, true, 0, 0), 1.25, kTol);
}

TEST(StickyHostLost, AGoneHostOrASpectatorIsLost)
{
	EXPECT_TRUE(ComputeHostLost(false, false, false, true));
	EXPECT_TRUE(ComputeHostLost(true, false, true, true));
}

TEST(StickyHostLost, ADeadHostIsLostUnlessItStaysPastDeath)
{
	EXPECT_TRUE(ComputeHostLost(true, true, false, false));
	EXPECT_FALSE(ComputeHostLost(true, true, false, true));
}

TEST(StickyHostLost, ALivingHostIsKept)
{
	EXPECT_FALSE(ComputeHostLost(true, false, false, false));
}

TEST(StickyPrev, MovesBackAsFarAsTheHostMoved)
{
	ExpectVec(ComputeStickPrev(V(110, 205, 41), V(100, 200, 8), V(96, 203, 0)), 106, 208, 33);
}

TEST(StickyLoops, StickingToItselfLoops)
{
	EXPECT_TRUE(ComputeStickLoops(1, 1, [](int) { return -1; }));
}

TEST(StickyLoops, AHostItHoldsThroughAChainLoops)
{
	// [MGOOOOOO] 3 is stuck to 2, which is stuck to 1: 1 cannot stick to 3.
	std::map<int, int> hosts = { { 3, 2 }, { 2, 1 } };
	const auto hostOf = [&hosts](int a) { const auto it = hosts.find(a); return it == hosts.end() ? -1 : it->second; };
	EXPECT_TRUE(ComputeStickLoops(1, 3, hostOf));
	EXPECT_FALSE(ComputeStickLoops(4, 3, hostOf));
}

TEST(StickyLoops, AChainPastItsLimitIsRefused)
{
	EXPECT_FALSE(ComputeStickLoops(-5, 0, [](int a) { return a + 1 < kMaxChain ? a + 1 : -1; }));
	EXPECT_TRUE(ComputeStickLoops(-5, 0, [](int a) { return a + 1; }));
}

// [MGOOOOOO] A stick sent for a new body goes quietly with its own wire flags, the machine's own flags left off; any other keeps its quiet as it was.
TEST(StickyRehost, ANewBodyGoesQuietly)
{
	EXPECT_EQ(ComputePendingWireFlags(STICK_Turns | STICK_SendPending | STICK_Rehosted), STICK_Turns | STICK_Quiet);
	EXPECT_EQ(ComputePendingWireFlags(STICK_Ceiling | STICK_SendPending), STICK_Ceiling);
	EXPECT_EQ(ComputePendingWireFlags(STICK_Quiet | STICK_Held | STICK_HostPending), STICK_Quiet);
}

// [MGOOOOOO] A new body's send goes quietly, but a stick whose own first send still waits keeps it loud so clients enter its Stick state.
TEST(StickyRehost, ANewBodyIsQuietUnlessTheFirstSendWaits)
{
	EXPECT_EQ(ComputeRehostFlags(STICK_Turns), STICK_Turns | STICK_SendPending | STICK_Rehosted);
	EXPECT_EQ(ComputeRehostFlags(STICK_Turns | STICK_SendPending), STICK_Turns | STICK_SendPending);
	EXPECT_EQ(ComputePendingWireFlags(ComputeRehostFlags(STICK_SendPending)), 0);
	EXPECT_EQ(ComputeRehostFlags(STICK_SendPending | STICK_Rehosted), STICK_SendPending | STICK_Rehosted);
}

// [MGOOOOOO] A morph or an unmorph (a dead host's too) carries the stick to the new body, a host going takes it to nothing, but a respawn leaves it on the corpse.
TEST(StickyRehost, ItFollowsANewBodyNotARespawn)
{
	EXPECT_TRUE(ComputeStickFollowsSubstitute(false, true));
	EXPECT_FALSE(ComputeStickFollowsSubstitute(true, true));
	EXPECT_TRUE(ComputeStickFollowsSubstitute(true, false));
	EXPECT_TRUE(ComputeStickFollowsSubstitute(false, false));
}

// [MGOOOOOO] 3 rides 2, which rides 1; 4 rides 1 too; 5 rides nothing.
std::map<int, int> BodyHosts()
{
	return { { 3, 2 }, { 2, 1 }, { 4, 1 } };
}

TEST(StickyBody, TheRootIsTheTopOfTheChain)
{
	const std::map<int, int> hosts = BodyHosts();
	const auto hostOf = [&hosts](int a) { const auto it = hosts.find(a); return it == hosts.end() ? -1 : it->second; };
	EXPECT_EQ(ComputeStickRoot(3, hostOf), 1);
	EXPECT_EQ(ComputeStickRoot(4, hostOf), 1);
	EXPECT_EQ(ComputeStickRoot(1, hostOf), 1);
	EXPECT_EQ(ComputeStickRoot(5, hostOf), 5);
}

TEST(StickyBody, AChainPastItsLimitStopsThere)
{
	EXPECT_EQ(ComputeStickRoot(0, [](int a) { return a + 1; }), kMaxChain);
}

TEST(StickyBody, RidersAndTheirHostsAreOneBody)
{
	const std::map<int, int> hosts = BodyHosts();
	const auto hostOf = [&hosts](int a) { const auto it = hosts.find(a); return it == hosts.end() ? -1 : it->second; };
	EXPECT_TRUE(ComputeOneBody(3, 1, hostOf));
	EXPECT_TRUE(ComputeOneBody(1, 3, hostOf));
	EXPECT_TRUE(ComputeOneBody(3, 4, hostOf));
	EXPECT_TRUE(ComputeOneBody(2, 1, hostOf));
	EXPECT_FALSE(ComputeOneBody(3, 5, hostOf));
	EXPECT_FALSE(ComputeOneBody(5, 6, hostOf));
	EXPECT_FALSE(ComputeOneBody(3, 3, hostOf));
}

TEST(StickyViewerAlpha, OnlyTheHostsViewerSeesItFaded)
{
	EXPECT_EQ(ComputeViewerAlpha(65536, false, 32768), 65536);
	EXPECT_EQ(ComputeViewerAlpha(65536, true, 32768), 32768);
	EXPECT_EQ(ComputeViewerAlpha(32768, true, 32768), 16384);
}

TEST(StickyViewerAlpha, TheFactorIsHeldBetweenNoneAndWhole)
{
	EXPECT_EQ(ComputeViewerAlpha(40000, true, -7), 0);
	EXPECT_EQ(ComputeViewerAlpha(40000, true, 70000), 40000);
}

TEST(StickyDrawnHost, OneTheSnapshotPosesFollowsNothing)
{
	EXPECT_EQ(ComputeDrawnHost(true, false, true, false, false, false), DRAWN_None);
	EXPECT_EQ(ComputeDrawnHost(false, true, true, false, true, true), DRAWN_None);
}

TEST(StickyDrawnHost, AMirrorOrAPlacedHostIsFollowedAsDrawn)
{
	EXPECT_EQ(ComputeDrawnHost(false, false, true, false, false, false), DRAWN_Host);
	EXPECT_EQ(ComputeDrawnHost(false, false, false, true, false, false), DRAWN_Host);
}

TEST(StickyDrawnHost, AHiddenCopyIsFollowedThroughItsMirror)
{
	EXPECT_EQ(ComputeDrawnHost(false, false, false, false, true, true), DRAWN_HostMirror);
	EXPECT_EQ(ComputeDrawnHost(false, false, false, false, true, false), DRAWN_None);
	EXPECT_EQ(ComputeDrawnHost(false, false, false, false, false, true), DRAWN_None);
}

TEST(StickyWire, Raw48Dot16IsHeldToThirtyTwoBits)
{
	EXPECT_EQ(ComputeToWire16(123456), 123456);
	EXPECT_EQ(ComputeToWire16(-123456), -123456);
	EXPECT_EQ(ComputeToWire16((int64_t)1 << 40), INT_MAX);
	EXPECT_EQ(ComputeToWire16(-((int64_t)1 << 40)), INT_MIN);
}

TEST(StickyWire, AStickAndAReleaseAreValid)
{
	WireStick w;
	EXPECT_TRUE(ComputeWireValid(w));
	w.flags = STICK_Lost;
	EXPECT_TRUE(ComputeWireValid(w));
	w.anchor = ANCHOR_Plane;
	w.stuckTo = STUCK_Ceiling;
	w.flags = STICK_Ceiling | STICK_Turns | STICK_Quiet;
	EXPECT_TRUE(ComputeWireValid(w));
	w.anchor = ANCHOR_Poly;
	w.stuckTo = STUCK_Wall;
	EXPECT_TRUE(ComputeWireValid(w));
}

TEST(StickyWire, OutOfRangeOrMismatchedFieldsAreRefused)
{
	WireStick w;
	w.anchor = ANCHOR_Poly + 1;
	w.stuckTo = STUCK_Wall;
	EXPECT_FALSE(ComputeWireValid(w));
	w.anchor = -1;
	EXPECT_FALSE(ComputeWireValid(w));
	w.anchor = ANCHOR_Actor;
	w.stuckTo = STUCK_Ceiling + 1;
	EXPECT_FALSE(ComputeWireValid(w));
	w.stuckTo = -1;
	EXPECT_FALSE(ComputeWireValid(w));
	// [MGOOOOOO] A hold, a pending send and a pending host are the machine's own, never sent.
	w.stuckTo = STUCK_Actor;
	w.flags = STICK_Held;
	EXPECT_FALSE(ComputeWireValid(w));
	w.flags = STICK_SendPending;
	EXPECT_FALSE(ComputeWireValid(w));
	w.flags = STICK_HostPending;
	EXPECT_FALSE(ComputeWireValid(w));
	// [MGOOOOOO] An anchor with nothing struck, or something struck with no anchor.
	w.flags = 0;
	w.stuckTo = STUCK_None;
	EXPECT_FALSE(ComputeWireValid(w));
	w.anchor = ANCHOR_None;
	w.stuckTo = STUCK_Wall;
	EXPECT_FALSE(ComputeWireValid(w));
}
