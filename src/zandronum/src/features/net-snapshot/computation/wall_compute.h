// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: wall_compute.h
//
// Description: The mirrors' wall clamp: how far an extrapolated ghost may go
// along its path before its box touches a line, and whether that line stops
// a body of its kind, from PIT_CheckLine's flags and P_TryMove's opening
// tests; and for a projectile, the actors it stops at, from PIT_CheckThing's
// missile branch. Pure: ghostactor.cpp walks the lines and actors, reads the
// flags and the opening, and keeps the census.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_WALL_COMPUTE_H__
#define __SNAP_WALL_COMPUTE_H__

#include <cstdint>
#include "basictypes.h"		// fixed_t, WORD

namespace zx { namespace netsnapshot {

// Narrow [s0, s1] to where o + d*s lies strictly inside (lo, hi).
void ComputeSweepSlab(double o, double d, double lo, double hi, double & s0, double & s1);

// PIT_CheckLine's contact test swept from (ox, oy) along (dx, dy) for a box of
// half-width r and the segment (x1, y1) to (x2, y2): the box overlaps the
// segment's bounding box and straddles its line, false if never both.
bool ComputeSweepLine(double ox, double oy, double dx, double dy, double r,
	double x1, double y1, double x2, double y2, double & s);

}} // namespace zx::netsnapshot

// An extrapolated ghost's path in map units, from (ox, oy) along (dx, dy) at
// `speed` a tic, up to `reach`, traced `traceLen`.
struct SnapWallPath
{
	double			ox, oy;
	double			dx, dy;
	double			speed;
	double			r;				// the box's half-width
	double			reach;
	double			traceLen;
};

// Where a path first touches a line: `s` along it, the opening point, the
// centre there, and the body's height.
struct SnapWallContact
{
	double			s;
	double			px, py;			// the opening point
	double			cx, cy;			// the centre
	double			z;
};

// What a line's flags say to a moving body.
struct SnapLineFlags
{
	bool			bBlockEverything;
	bool			bBlockProjectile;
	bool			bRailing;
	bool			bBlocking;
	bool			bBlockMonsters;
	bool			bBlockFloaters;
};

// The body's defaults that the line and opening tests read.
struct SnapBodyFlags
{
	bool			bNoBlockMonst;
	bool			bFloat;
	bool			bCeilingHugger;
	bool			bFloorHugger;
	bool			bMissile;
	bool			bStepMissile;
	double			height;			// fixed units
	double			maxStep;		// fixed units
};

namespace zx { namespace netsnapshot {

// The path of a pose's wire velocity (fixed units a tic) from its origin over
// its cap, for a box of `radius`; false when it does not move across.
bool ComputeWallPath(fixed_t vx, fixed_t vy, unsigned int exCapMS, fixed_t radius,
	fixed_t ox, fixed_t oy, SnapWallPath& p);

// Whether the lines treat a body as a projectile: a projectile by default, an
// MBF bouncer, or a non-monster whose wire bits flag it a missile.
bool ComputeWallProjectile(bool bMissile, bool bBounceMBF, bool bMonster, WORD misc);

// [MGOOOOOO] Whether an extrapolated mirror goes through a wall, floor or ceiling as the server's burrowing missile does: its class burrows that surface and no face ahead stops the server's (features/burrow).
bool ComputeMirrorBurrows(bool bClassBurrows, bool bStopsAhead);

// [Kaori-Chani] Where the path's centre crosses the segment from (x1, y1) along (lx, ly), within
// its trace, false if it never does.
bool ComputeCentreCrossing(const SnapWallPath& p, double x1, double y1, double lx, double ly,
	double& s);

// [Kaori-Chani] The path's contact with the segment from (x1, y1) along (lx, ly), its centre's
// crossing for a zero radius or a line the box already overlaps: false for none within the reach
// nearer than `best` (negative: none).
bool ComputeWallContact(const SnapWallPath& p, double x1, double y1, double lx, double ly,
	double best, double oz, double vz, double accelZ, SnapWallContact& c);

// [Kaori-Chani] The box the path's own box sweeps from `from` to `to` along its trace, which holds
// every line and actor it can touch there, as the server's missile finds them by its box.
void ComputeSweptBox(const SnapWallPath& p, double from, double to, double& left, double& bottom,
	double& right, double& top);

// [Kaori-Chani] The xy box, raw and a unit wider each way, a sweep reads planes in: the path's box
// widened by `widen`, out to its trace or its last tic step's end, whichever is further.
void ComputeTraceBox(const SnapWallPath& p, double widen, int64_t box[4]);

// [Kaori-Chani] The nearer of two stops, a line's, an actor's or a plane's, each negative for none.
float ComputeNearerStop(float lineStop, float thingStop);

// [Kaori-Chani] How far along a path from its origin a place lies, in map units.
double ComputePathAlong(const fixed_t origin[3], const fixed_t at[3]);

// [Kaori-Chani] An extrapolated place held at a stop along its path from the origin, its z on the
// arc at the stop's time; false, the place as it was, short of the stop or with none (below 0).
bool ComputeStopClamp(float stop, const fixed_t origin[3], const fixed_t vel[3], double accelZ,
	fixed_t at[3]);

// [Kaori-Chani] Where along a path its box first touches a plane in tic step k, by plane-impact's
// rule on its gap to the plane at the step's ends: negative for none, or past its reach.
double ComputePlaneStop(const SnapWallPath& p, unsigned int k, int64_t gapFrom, int64_t gapTo);

// Whether a two-sided line's flags stop the body outright; sets bRail for a
// railing, which raises the opening's bottom instead.
bool ComputeLineFlagsBlock(const SnapLineFlags& l, const SnapBodyFlags& b, bool bProjectile,
	bool& bRail);

// Whether an opening from `bottom` to `top` stops a body at height z: too
// short for it, its top above the opening, or a step too high to climb (a
// missile climbs none).
bool ComputeOpeningBlocks(const SnapBodyFlags& b, double top, double bottom, double z);

}} // namespace zx::netsnapshot

// [Kaori-Chani] What PIT_CheckThing's missile branch reads of an actor in a projectile's path and
// of the projectile, with ThruBits' pass, by the mirror's own groups, in bMayPass.
struct SnapThingHit
{
	bool			bSolid, bShootable, bNonShootable, bGhost, bSpectral, bReflective;
	bool			bSelf, bShooter, bThruActors, bMayPass;
	bool			bThruGhost, bRipper, bBounceActors, bSpectralMissile, bHitOwner;
	// [Kaori-Chani] Each may be burrowing, the actor is one body with the missile or its shooter,
	// the missile's class overrides SpecialMissileHit, or shoot-through-allies passes the actor.
	bool			bBurrows, bThingBurrows, bOneBody, bShooterBody, bSpecialHit, bAllies;
	// [Kaori-Chani] Whether the client knows the shooter, and else whether the actor is in a chain.
	bool			bShooterKnown, bInChain;
	// [Kaori-Chani] +THRUSPECIES and the actor of the missile's species, +MTHRUSPECIES and of its
	// shooter's.
	bool			bThruSpecies, bSameSpecies, bMThruSpecies, bShooterSpecies;
};

// [Kaori-Chani] What PLAYER_CannotAffectAllyWith reads of a missile's shooter and an actor in its
// path: each one's player, -1 for a non-player, the shooter kSnapAllyNone or kSnapAllyUnknown.
struct SnapAllies
{
	bool			bOn, bForced, bDoll, bCoop, bTeams;
	int				shooter, thing;
	int				shooterTeam, thingTeam;		// [Kaori-Chani] a player's team, -1 for none
	bool			bShooterFriendly, bThingFriendly;
	// [Kaori-Chani] A non-player's designated team (-1 none), each side's friend player (player
	// + 1, 0 none) and that player's team (-1 none).
	int				shooterDesignated, thingDesignated;
	int				shooterFriendPlayer, thingFriendPlayer;
	int				shooterFriendTeam, thingFriendTeam;
};

// [Kaori-Chani] The tics a lost frame's records take to come again over the reorder window and the
// round trip: one each for the ack, the resend and the ping's rounding.
#define SNAP_THINGSTOP_SLACK	3

// [Kaori-Chani] What a projectile mirror's walks over the actors in its way have settled.
struct SnapThingWalk
{
	int				doneTic;		// no stop up to here, by the places told
	int				hitTic;			// the tic it stops on, under bHit
	int				newestTic;		// the newest tic told as it was walked
	int				walkTic;		// and the client's own
	bool			bHit;
	unsigned int	hitId;			// the ghost of the actor it stops at, 0 for none
};

namespace zx { namespace netsnapshot {

// [Kaori-Chani] Whether the server's projectile stops at the actor, shootable or else solid, unless
// a flag or its shooter lets it pass, or it may be bounced, reflected or ripped (unsure: no stop).
bool ComputeThingStops(const SnapThingHit& h);

// [Kaori-Chani] The shooter of a missile whose enter named one the client hasn't resolved.
const int kSnapAllyUnknown = -2;
// [Kaori-Chani] The shooter of a missile whose enter named none.
const int kSnapAllyNone = -3;

// [Kaori-Chani] Whether a missile is burrowing: by its run, or for a mirror, which no run reaches,
// by the wire's burrow bit.
bool ComputeMayBurrow(bool bMissile, bool bMirror, bool bWireBurrowing, bool bRunning);

// [Kaori-Chani] The tics a stop on a tic whose frame was lost holds past the first one heard after
// it, by which its hit's record has been sent again, or it was none: for a ping in milliseconds.
int ComputeThingHold(unsigned int pingMS);

// [Kaori-Chani] Whether a frame walks a projectile mirror's actors: on a new record or tic, and as
// more tics are told, but not at a stop on one whose frame was lost (not `bHeard`) and that is past
// `settledTic`, the newest a loss on which is settled (ComputeHeardSettled).
bool ComputeThingWalks(const SnapThingWalk& w, bool bRecord, int gameTic, int newestTic,
	bool bHeard, int settledTic);

// [Kaori-Chani] The tic step a place `along` a path is in, 0 at its origin.
int ComputeStepOf(double along, double speed);

// [Kaori-Chani] The tic steps such a walk looks at, from `first` on to the one returned: past those
// settled, and a step past `along`, which a frame beside the next tic may draw.
int ComputeThingSteps(const SnapThingWalk& w, int baseTic, int settledTic, double along,
	double speed, int& first);

// [Kaori-Chani] What a walk found, the step it stops in or 0, on a path counted from `baseTic`: the
// steps short of it that told tics settle are not looked at again.
void ComputeThingWalked(SnapThingWalk& w, int baseTic, int newestTic, int gameTic, double along,
	double speed, int hitStep);

// [Kaori-Chani] Whether an actor drawn at (tx, ty) may meet the path from `from` to `to` on any tic
// of it, `drift` units from there at most.
bool ComputeThingNear(const SnapWallPath& p, double tx, double ty, double hitRadius, double from,
	double to, double drift);

// [Kaori-Chani] Whether an actor whose places on the path's tics all lie in a box may meet it.
bool ComputeBoxNear(const SnapWallPath& p, double left, double bottom, double right, double top,
	double hitRadius, double from, double to);

// [Kaori-Chani] The cap a full sweep looks to: the pose's, and aheadTics more where stops may be
// reused.
unsigned int ComputeSweepCapMS(unsigned int capMS, int aheadTics);

// [Kaori-Chani] The tics of a record's path its first sweep looks to: the server's wait for the
// next record and a little more, so only a mirror whose next one is late needs the rest.
#define SNAP_SWEEP_FIRST_TICS	18

// [Kaori-Chani] The cap a record's first sweep looks to: those tics of the pose's, or all of it for
// a mirror already within a tic of their end.
unsigned int ComputeSweepFirstMS(unsigned int capMS, double along, double speed);

// [Kaori-Chani] Whether a mirror passes the end of what was swept of its cap in the `tics` to its
// next visit, with no stop before that end, so the rest is swept now.
bool ComputeSweepShort(unsigned int sweptMS, unsigned int capMS, float stop, double along,
	double speed, int tics);

// [Kaori-Chani] How far along the path a sweep goes on once a line stops it at `best`: to where its
// box leaves that line, as one that joins its end may lie in the corridor there.
double ComputeStopSearched(const SnapWallPath& p, double best, double x1, double y1, double x2,
	double y2);

// [Kaori-Chani] Whether a path's box, swept to its reach, touches the segment: a line within its
// half-width of the path, one wholly behind the origin not counted.
bool ComputeCorridorTouches(const SnapWallPath& p, double x1, double y1, double x2, double y2);

// [Kaori-Chani] Whether a full sweep's stops may be reused: its widened path touched no line, or
// only the one-sided line its stop is on.
bool ComputeCorridorClean(unsigned int touched, bool bOnlyTheStop, bool bStopOneSided);

// [Kaori-Chani] The whole tics n, 1 to aheadLeft, by which a record's origin lies along the path
// swept from `was` at `vel` a tic, each axis within tolRaw, 0 for none or anything else changed.
// A mover slower than the tolerance a tic gets 0, as the sweep's spare tic covers no more.
int ComputeWallContinues(const int64_t was[3], const int64_t now[3], const int64_t vel[3],
	bool bSame, int aheadLeft, int64_t tolRaw);

// [Kaori-Chani] A stop found from an origin `back` units behind along the path, from the new one,
// one of none kept; false where the path has passed it, which sweeps in full.
bool ComputeStopShift(float stop, double back, float& out);

// [Kaori-Chani] Whether a class of this name overrides SpecialMissileHit, as only Hexen's lightning
// and Bloodscourge do, since DECORATE can't.
bool ComputeOverridesMissileHit(const char* className);

// [Kaori-Chani] Whether shoot-through-allies passes the actor, as IsTeammate and IsFriend have it,
// and wherever some shooter could be its ally while the shooter is unresolved (unsure flies on).
bool ComputeAlliesPass(const SnapAllies& a);

// [Kaori-Chani] The first time in t0..t1 the path's height lies in bottom..top, false if never.
bool ComputeBandEntry(double t0, double t1, double oz, double vz, double accelZ, double bottom,
	double top, double& t);

// [Kaori-Chani] Where the path first stands in an actor's box, or its polygon of `sides`, at (tx,
// ty) and in bottom..top, from `since` along it on: false if it starts inside, has left it by
// `since`, never does, or does past reach, `best` or `until`.
bool ComputeThingContact(const SnapWallPath& p, double tx, double ty, double hitRadius, int sides,
	double bottom, double top, double best, double oz, double vz, double accelZ,
	SnapWallContact& c, double since = 0.0, double until = 1e30);

}} // namespace zx::netsnapshot

#endif // __SNAP_WALL_COMPUTE_H__
