// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: wall_compute.cpp
//
// Description: The mirrors' wall clamp. See wall_compute.h.
//
//-----------------------------------------------------------------------------

#include <math.h>
#include <string.h>

#include "doomdef.h"			// TICRATE
#include "features/net-snapshot/format.h"		// MissileFlagged
#include "features/net-snapshot/computation/wall_compute.h"
#include "features/hitshape/computation/hitshape_compute.h"	// [Kaori-Chani] a polygon hit shape
#include "features/burrow/computation/burrow_compute.h"	// [Kaori-Chani] a burrowing pair
#include "features/plane-impact/computation/planeimpact_compute.h"	// [Kaori-Chani] contact

using namespace zx::netsnapshot;

void zx::netsnapshot::ComputeSweepSlab(double o, double d, double lo, double hi, double & s0, double & s1)
{
	if (fabs(d) < 1e-9)
	{
		if ((o <= lo) || (o >= hi))
			s1 = s0 - 1.0;			// never inside
		return;
	}
	double a = (lo - o) / d, b = (hi - o) / d;
	if (a > b) { const double tmp = a; a = b; b = tmp; }
	if (a > s0) s0 = a;
	if (b < s1) s1 = b;
}

// [Kaori-Chani] The span [s0, s1] of the path over which the box touches the segment, empty
// where s0 >= s1, ComputeSweepLine's three slabs.
static void wall_SweepSpan(double ox, double oy, double dx, double dy, double r, double x1,
	double y1, double x2, double y2, double & s0, double & s1)
{
	const double lx = x2 - x1, ly = y2 - y1;
	const double len = sqrt(lx * lx + ly * ly);
	s0 = -1e30;
	s1 = 1e30;
	if (len <= 0.0)
	{
		s1 = s0;
		return;
	}
	ComputeSweepSlab(ox, dx, ((x1 < x2) ? x1 : x2) - r, ((x1 > x2) ? x1 : x2) + r, s0, s1);
	ComputeSweepSlab(oy, dy, ((y1 < y2) ? y1 : y2) - r, ((y1 > y2) ? y1 : y2) + r, s0, s1);
	const double nx = -ly / len, ny = lx / len;
	const double e = r * (fabs(nx) + fabs(ny));
	ComputeSweepSlab((ox - x1) * nx + (oy - y1) * ny, dx * nx + dy * ny, -e, e, s0, s1);
}

bool zx::netsnapshot::ComputeSweepLine(double ox, double oy, double dx, double dy, double r,
	double x1, double y1, double x2, double y2, double & s)
{
	double s0 = 0.0, s1 = 0.0;
	wall_SweepSpan(ox, oy, dx, dy, r, x1, y1, x2, y2, s0, s1);
	s = s0;
	return s0 < s1;
}

bool zx::netsnapshot::ComputeWallPath(fixed_t vx, fixed_t vy, unsigned int exCapMS, fixed_t radius,
	fixed_t ox, fixed_t oy, SnapWallPath& p)
{
	const double F = 65536.0;
	const double fvx = (double)vx / F, fvy = (double)vy / F;
	const double speed = sqrt(fvx * fvx + fvy * fvy);		// units per tic
	if (speed <= 0.0)
		return false;
	p.speed = speed;
	p.r = (double)radius / F;
	p.reach = speed * (double)exCapMS * (double)TICRATE / 1000.0;
	p.traceLen = p.reach + p.r * 1.41421356;
	p.dx = fvx / speed;
	p.dy = fvy / speed;
	p.ox = (double)ox / F;
	p.oy = (double)oy / F;
	return true;
}

bool zx::netsnapshot::ComputeWallProjectile(bool bMissile, bool bBounceMBF, bool bMonster, WORD misc)
{
	return bMissile || bBounceMBF || ((bMonster == false) && MissileFlagged(misc));
}

bool zx::netsnapshot::ComputeCentreCrossing(const SnapWallPath& p, double x1, double y1, double lx,
	double ly, double& s)
{
	const double den = p.dx * ly - p.dy * lx;
	if (fabs(den) < 1e-12)
		return false;
	const double wx = x1 - p.ox, wy = y1 - p.oy;
	const double u = (p.dy * wx - p.dx * wy) / den;
	s = (wx * ly - wy * lx) / den;
	return (u >= 0.0) && (u <= 1.0) && (s >= 0.0) && (s <= p.traceLen);
}

bool zx::netsnapshot::ComputeWallContact(const SnapWallPath& p, double x1, double y1, double lx, double ly,
	double best, double oz, double vz, double accelZ, SnapWallContact& c)
{
	const double len2 = lx * lx + ly * ly;
	if (len2 <= 0.0)
		return false;
	// [Kaori-Chani] The centre's crossing if a zero radius leaves no interval.
	double s;
	double crossing = 0.0;
	if (ComputeSweepLine(p.ox, p.oy, p.dx, p.dy, p.r, x1, y1, x1 + lx, y1 + ly, s))
	{
		// [Kaori-Chani] One the box overlaps at the origin counts only where the centre crosses it,
		// as a record leaves the server's missile clear of a line, its rounding aside.
		if ((s <= 0.0) && (ComputeCentreCrossing(p, x1, y1, lx, ly, crossing) == false))
			return false;
	}
	else if (ComputeCentreCrossing(p, x1, y1, lx, ly, s) == false)
		return false;
	if (s < 0.0)
		s = 0.0;
	if ((s > p.reach) || ((best >= 0.0) && (s >= best)))
		return false;

	// The engine's opening point: the segment's nearest to the centre.
	const double cx = p.ox + p.dx * s, cy = p.oy + p.dy * s;
	double u = ((cx - x1) * lx + (cy - y1) * ly) / len2;
	u = (u < 0.0) ? 0.0 : ((u > 1.0) ? 1.0 : u);
	const double t = s / p.speed;
	c.s = s;
	c.px = x1 + lx * u;
	c.py = y1 + ly * u;
	c.cx = cx;
	c.cy = cy;
	c.z = oz + vz * t + 0.5 * accelZ * t * t;
	return true;
}

void zx::netsnapshot::ComputeSweptBox(const SnapWallPath& p, double from, double to, double& left,
	double& bottom, double& right, double& top)
{
	const double end = (to < p.traceLen) ? to : p.traceLen;
	const double sx = p.ox + p.dx * from, sy = p.oy + p.dy * from;
	const double ex = p.ox + p.dx * end, ey = p.oy + p.dy * end;
	left = ((sx < ex) ? sx : ex) - p.r;
	right = ((sx > ex) ? sx : ex) + p.r;
	bottom = ((sy < ey) ? sy : ey) - p.r;
	top = ((sy > ey) ? sy : ey) + p.r;
}

void zx::netsnapshot::ComputeTraceBox(const SnapWallPath& p, double widen, int64_t box[4])
{
	SnapWallPath w = p;
	w.r += widen;
	w.traceLen = w.reach + w.r * 1.41421356;
	const double past = w.reach + w.speed;
	if (past > w.traceLen)
		w.traceLen = past;
	double left = 0.0, bottom = 0.0, right = 0.0, top = 0.0;
	ComputeSweptBox(w, 0.0, w.traceLen, left, bottom, right, top);
	const double F = 65536.0;
	box[0] = (int64_t)floor(left * F) - (int64_t)F;
	box[1] = (int64_t)floor(bottom * F) - (int64_t)F;
	box[2] = (int64_t)ceil(right * F) + (int64_t)F;
	box[3] = (int64_t)ceil(top * F) + (int64_t)F;
}

float zx::netsnapshot::ComputeNearerStop(float lineStop, float thingStop)
{
	if (lineStop < 0.0f)
		return thingStop;
	if (thingStop < 0.0f)
		return lineStop;
	return (thingStop < lineStop) ? thingStop : lineStop;
}

double zx::netsnapshot::ComputePlaneStop(const SnapWallPath& p, unsigned int k, int64_t gapFrom,
	int64_t gapTo)
{
	// [Kaori-Chani] The step in raw fixed units, as the server's missile takes its share back.
	const int64_t step = (int64_t)(p.speed * 65536.0);
	const zx::planeimpact::ContactBack back = zx::planeimpact::ComputeContactBack(step, 0, gapFrom,
		gapTo);
	if (back.crossed == false)
		return -1.0;
	const double s = (double)k * p.speed - (double)back.x / 65536.0;
	return (s <= p.reach) ? s : -1.0;
}

bool zx::netsnapshot::ComputeLineFlagsBlock(const SnapLineFlags& l, const SnapBodyFlags& b, bool bProjectile,
	bool& bRail)
{
	bRail = false;
	if ((bProjectile == false) || l.bBlockEverything || l.bBlockProjectile)
	{
		if (l.bRailing)
			bRail = true;
		else if (l.bBlocking || l.bBlockEverything
			|| ((b.bNoBlockMonst == false) && l.bBlockMonsters)
			|| (bProjectile && l.bBlockProjectile)
			|| (b.bFloat && l.bBlockFloaters))
			return true;
	}
	return false;
}

bool zx::netsnapshot::ComputeMirrorBurrows(bool bClassBurrows, bool bStopsAhead)
{
	return bClassBurrows && !bStopsAhead;
}

bool zx::netsnapshot::ComputeOpeningBlocks(const SnapBodyFlags& b, double top, double bottom, double z)
{
	const double h = b.height;
	if ((top - bottom) < h)
		return true;
	if ((b.bCeilingHugger == false) && ((z + h) > top))
		return true;
	if (b.bFloorHugger == false)
	{
		if (b.bMissile && (b.bStepMissile == false))
		{
			if (bottom > z)
				return true;		// missiles do not climb steps
		}
		else if ((bottom - z) > b.maxStep)
			return true;
	}
	return false;
}

bool zx::netsnapshot::ComputeThingStops(const SnapThingHit& h)
{
	if (h.bSelf || h.bMayPass || h.bThruActors || h.bNonShootable)
		return false;
	// [Kaori-Chani] A species flag passes its species, +MTHRUSPECIES all for a shooter unknown.
	if (h.bThruSpecies && h.bSameSpecies)
		return false;
	if (h.bMThruSpecies && ((h.bShooterKnown == false) || h.bShooterSpecies))
		return false;
	// [Kaori-Chani] Two burrowers pass, as one is inside the solid, and so do one body's parts.
	if (zx::burrow::ComputeRunsPass(h.bBurrows, h.bThingBurrows))
		return false;
	// [Kaori-Chani] With no shooter known, any actor in a chain may be its shooter's body.
	const bool bShooterBody = h.bShooterKnown ? h.bShooterBody : h.bInChain;
	if (h.bOneBody || (bShooterBody && (h.bHitOwner == false)))
		return false;
	// [Kaori-Chani] Allies pass, and a class overriding SpecialMissileHit flies on, as it may.
	if (h.bAllies || h.bSpecialHit)
		return false;
	if (h.bGhost && h.bThruGhost)
		return false;
	if (h.bShooter && (h.bHitOwner == false))
		return false;
	// [Kaori-Chani] A bouncer off actors and a reflected one turn rather than stop.
	if (h.bBounceActors || h.bReflective)
		return false;
	if (h.bShootable == false)
		return h.bSolid;
	if (h.bSpectral && (h.bSpectralMissile == false))
		return false;
	return h.bRipper == false;
}

bool zx::netsnapshot::ComputeMayBurrow(bool bMissile, bool bMirror, bool bWireBurrowing,
	bool bRunning)
{
	if (bMissile == false)
		return false;
	return bMirror ? bWireBurrowing : bRunning;
}

int zx::netsnapshot::ComputeThingHold(unsigned int pingMS)
{
	const unsigned int tics = ((pingMS * TICRATE) + 999) / 1000;
	return SNAP_REORDER_WINDOW + SNAP_THINGSTOP_SLACK + (int)((tics < TICRATE) ? tics : TICRATE);
}

bool zx::netsnapshot::ComputeThingWalks(const SnapThingWalk& w, bool bRecord, int gameTic,
	int newestTic, bool bHeard, int settledTic)
{
	if (bRecord)
		return true;
	if (w.bHit && (w.hitTic <= w.newestTic))
		return bHeard || (w.hitTic <= settledTic);
	return (gameTic != w.walkTic) || (w.bHit && (newestTic != w.newestTic));
}

int zx::netsnapshot::ComputeStepOf(double along, double speed)
{
	return (speed > 0.0) ? (int)ceil((along / speed) - 1e-6) : 0;
}

int zx::netsnapshot::ComputeThingSteps(const SnapThingWalk& w, int baseTic, int settledTic,
	double along, double speed, int& first)
{
	int from = baseTic;
	if (w.doneTic > from)
		from = w.doneTic;
	if (settledTic > from)
		from = settledTic;
	first = from - baseTic + 1;
	return ComputeStepOf(along, speed) + 1;
}

void zx::netsnapshot::ComputeThingWalked(SnapThingWalk& w, int baseTic, int newestTic, int gameTic,
	double along, double speed, int hitStep)
{
	w.bHit = (hitStep > 0);
	w.hitTic = baseTic + hitStep;
	w.newestTic = newestTic;
	w.walkTic = gameTic;
	int done = w.bHit ? (w.hitTic - 1) : (baseTic + ComputeStepOf(along, speed));
	if (done > newestTic)
		done = newestTic;
	if (done > w.doneTic)
		w.doneTic = done;
}

bool zx::netsnapshot::ComputeThingNear(const SnapWallPath& p, double tx, double ty,
	double hitRadius, double from, double to, double drift)
{
	const double ax = tx - p.ox, ay = ty - p.oy;
	const double along = (ax * p.dx) + (ay * p.dy);
	const double off = fabs((ax * p.dy) - (ay * p.dx));
	const double far = ((hitRadius + p.r) * 1.41421357) + drift;
	return (off <= far) && (along >= from - far) && (along <= to + far);
}

bool zx::netsnapshot::ComputeBoxNear(const SnapWallPath& p, double left, double bottom,
	double right, double top, double hitRadius, double from, double to)
{
	// [Kaori-Chani] As an actor at its middle that drifted to a corner at most.
	const double w = (right - left) * 0.5, h = (top - bottom) * 0.5;
	return ComputeThingNear(p, left + w, bottom + h, hitRadius, from, to, sqrt((w * w) + (h * h)));
}

unsigned int zx::netsnapshot::ComputeSweepCapMS(unsigned int capMS, int aheadTics)
{
	if (aheadTics <= 0)
		return capMS;
	return capMS + ((unsigned int)aheadTics * 1000 + TICRATE - 1) / TICRATE;
}

// [Kaori-Chani] Whether so many tics more take a mirror past the first `sweptMS` of its path.
static bool wall_NearsEnd(unsigned int sweptMS, double along, double speed, int tics)
{
	return along + (speed * (double)tics) > speed * (double)sweptMS * (double)TICRATE / 1000.0;
}

unsigned int zx::netsnapshot::ComputeSweepFirstMS(unsigned int capMS, double along, double speed)
{
	const unsigned int firstMS = SNAP_SWEEP_FIRST_TICS * 1000 / TICRATE;
	return ((firstMS >= capMS) || wall_NearsEnd(firstMS, along, speed, 1)) ? capMS : firstMS;
}

bool zx::netsnapshot::ComputeSweepShort(unsigned int sweptMS, unsigned int capMS, float stop,
	double along, double speed, int tics)
{
	if ((sweptMS >= capMS) || (wall_NearsEnd(sweptMS, along, speed, tics) == false))
		return false;
	return (stop < 0.0f)
		|| ((double)stop > speed * (double)sweptMS * (double)TICRATE / 1000.0);
}

double zx::netsnapshot::ComputeStopSearched(const SnapWallPath& p, double best, double x1,
	double y1, double x2, double y2)
{
	double s0 = 0.0, s1 = 0.0;
	wall_SweepSpan(p.ox, p.oy, p.dx, p.dy, p.r, x1, y1, x2, y2, s0, s1);
	const double end = (s1 < p.traceLen) ? s1 : p.traceLen;
	return (end > best) ? end : best;
}

bool zx::netsnapshot::ComputeCorridorTouches(const SnapWallPath& p, double x1, double y1,
	double x2, double y2)
{
	double s0 = 0.0, s1 = 0.0;
	wall_SweepSpan(p.ox, p.oy, p.dx, p.dy, p.r, x1, y1, x2, y2, s0, s1);
	return (s0 < s1) && (s1 >= 0.0) && (s0 <= p.reach);
}

bool zx::netsnapshot::ComputeCorridorClean(unsigned int touched, bool bOnlyTheStop,
	bool bStopOneSided)
{
	return (touched == 0) || ((touched == 1) && bOnlyTheStop && bStopOneSided);
}

int zx::netsnapshot::ComputeWallContinues(const int64_t was[3], const int64_t now[3],
	const int64_t vel[3], bool bSame, int aheadLeft, int64_t tolRaw)
{
	if ((bSame == false) || (aheadLeft <= 0) || (tolRaw <= 0))
		return 0;
	const int64_t ax = (vel[0] < 0) ? -vel[0] : vel[0];
	const int64_t ay = (vel[1] < 0) ? -vel[1] : vel[1];
	if (((ax > ay) ? ax : ay) < tolRaw)
		return 0;
	for (int n = 1; n <= aheadLeft; ++n)
	{
		bool bOn = true;
		for (int i = 0; i < 3; ++i)
		{
			const int64_t d = now[i] - (was[i] + vel[i] * n);
			if ((d > tolRaw) || (d < -tolRaw))
				bOn = false;
		}
		if (bOn)
			return n;
	}
	return 0;
}

bool zx::netsnapshot::ComputeStopShift(float stop, double back, float& out)
{
	if (stop < 0.0f)
	{
		out = stop;
		return true;
	}
	const double d = (double)stop - back;
	if (d < 0.0)
		return false;
	out = (float)d;
	return true;
}

bool zx::netsnapshot::ComputeOverridesMissileHit(const char* className)
{
	static const char* const kOverrides[] = { "Lightning", "LightningZap", "MageStaffFX2" };
	for (const char* const name : kOverrides)
	{
		if ((className != NULL) && (strcmp(className, name) == 0))
			return true;
	}
	return false;
}

// [Kaori-Chani] IsTeammate's team for one side: a player's own, else its designated team, else its
// friend player's, -1 for none.
static int wall_AllyTeam(int player, int team, int designated, int friendTeam)
{
	if (player >= 0)
		return team;
	return (designated >= 0) ? designated : friendTeam;
}

bool zx::netsnapshot::ComputeAlliesPass(const SnapAllies& a)
{
	// [Kaori-Chani] No shooter has no allies, as PLAYER_CannotAffectAllyWith needs both actors.
	if ((a.bOn == false) || a.bForced || a.bDoll || (a.shooter == kSnapAllyNone))
		return false;
	if (a.shooter == kSnapAllyUnknown)
	{
		// [Kaori-Chani] Some shooter could be its ally: a player for a player, or a friend.
		if (a.thing >= 0)
			return (a.bCoop && (a.bTeams == false)) || (a.bTeams && (a.thingTeam >= 0))
				|| a.bThingFriendly;
		return a.bTeams || a.bThingFriendly;
	}
	if ((a.shooter >= 0) && (a.thing >= 0))
	{
		if (a.shooter == a.thing)
			return false;
		if (a.bTeams)
			return (a.shooterTeam >= 0) && (a.shooterTeam == a.thingTeam);
		return a.bCoop;
	}
	if ((a.shooter < 0) && (a.thing < 0))
		return false;
	// [Kaori-Chani] One player: teammates by each side's team, then two friendlies are friends.
	const int shooterTeam = wall_AllyTeam(a.shooter, a.shooterTeam, a.shooterDesignated,
		a.shooterFriendTeam);
	const int thingTeam = wall_AllyTeam(a.thing, a.thingTeam, a.thingDesignated, a.thingFriendTeam);
	if (a.bTeams && (shooterTeam >= 0) && (shooterTeam == thingTeam))
		return true;
	if ((a.bShooterFriendly == false) || (a.bThingFriendly == false))
		return false;
	if (a.bCoop)
		return true;
	// [Kaori-Chani] Outside co-op, by friend players: one is its own teammate, two by their teams.
	if ((a.shooterFriendPlayer == 0) || (a.thingFriendPlayer == 0))
		return false;
	if (a.shooterFriendPlayer == a.thingFriendPlayer)
		return true;
	return a.bTeams && (a.shooterFriendTeam >= 0) && (a.shooterFriendTeam == a.thingFriendTeam);
}

bool zx::netsnapshot::ComputeBandEntry(double t0, double t1, double oz, double vz, double accelZ,
	double bottom, double top, double& t)
{
	const double z0 = oz + vz * t0 + 0.5 * accelZ * t0 * t0;
	if ((z0 >= bottom) && (z0 <= top))
	{
		t = t0;
		return true;
	}
	// [Kaori-Chani] From outside, the height first reaches the band where it crosses an edge.
	double first = -1.0;
	const auto take = [&](double r) {
		if ((r > t0) && (r <= t1) && ((first < 0.0) || (r < first)))
			first = r;
	};
	const double levels[2] = { bottom, top };
	for (const double level : levels)
	{
		if (fabs(accelZ) < 1e-12)
		{
			if (fabs(vz) >= 1e-12)
				take((level - oz) / vz);
			continue;
		}
		const double disc = vz * vz - 2.0 * accelZ * (oz - level);
		if (disc < 0.0)
			continue;
		const double root = sqrt(disc);
		take((-vz - root) / accelZ);
		take((-vz + root) / accelZ);
	}
	if (first < 0.0)
		return false;
	t = first;
	return true;
}

bool zx::netsnapshot::ComputeThingContact(const SnapWallPath& p, double tx, double ty,
	double hitRadius, int sides, double bottom, double top, double best, double oz, double vz,
	double accelZ, SnapWallContact& c, double since, double until)
{
	// [Kaori-Chani] PIT_CheckThing's blockdist: the hit shape widened by the projectile's radius.
	const double blockdist = hitRadius + p.r;
	double s0, s1;
	if (sides > zx::hitshape::kHitSidesBox)
	{
		const zx::hitshape::HitSpan span = zx::hitshape::ComputeHitRaySpan(p.ox - tx, p.oy - ty,
			p.dx, p.dy, blockdist, sides);
		if (span.hit == false)
			return false;
		s0 = span.enter;
		s1 = span.exit;
	}
	else
	{
		if (blockdist <= 0.0)
			return false;
		s0 = -1e30;
		s1 = 1e30;
		ComputeSweepSlab(p.ox, p.dx, tx - blockdist, tx + blockdist, s0, s1);
		ComputeSweepSlab(p.oy, p.dy, ty - blockdist, ty + blockdist, s0, s1);
		if (s0 >= s1)
			return false;
	}
	// [Kaori-Chani] One the path starts inside is passed: the server's projectile would have
	// stopped there already, so it is the shooter or something a rule lets through.
	if (s0 <= 0.0)
		return false;
	// [Kaori-Chani] One the projectile had passed by then is behind it, and one that came onto it
	// there stops it there.
	if (s1 <= since)
		return false;
	const double sFrom = (s0 > since) ? s0 : since;
	// [Kaori-Chani] The height over the whole crossing, up to the reach, not only at its entry.
	double sEnd = (s1 < p.reach) ? s1 : p.reach;
	sEnd = (sEnd < until) ? sEnd : until;
	double t;
	if ((sFrom > sEnd) || (ComputeBandEntry(sFrom / p.speed, sEnd / p.speed, oz, vz, accelZ,
		bottom, top, t) == false))
		return false;
	const double s = t * p.speed;
	if ((best >= 0.0) && (s >= best))
		return false;
	const double z = oz + vz * t + 0.5 * accelZ * t * t;
	c.s = s;
	c.cx = p.ox + p.dx * s;
	c.cy = p.oy + p.dy * s;
	c.px = c.cx;
	c.py = c.cy;
	c.z = z;
	return true;
}

double zx::netsnapshot::ComputePathAlong(const fixed_t origin[3], const fixed_t at[3])
{
	const double ex = ((double)at[0] - (double)origin[0]) / 65536.0;
	const double ey = ((double)at[1] - (double)origin[1]) / 65536.0;
	return sqrt(ex * ex + ey * ey);
}

bool zx::netsnapshot::ComputeStopClamp(float stop, const fixed_t origin[3], const fixed_t vel[3],
	double accelZ, fixed_t at[3])
{
	if (stop < 0.0f)
		return false;
	const double along = ComputePathAlong(origin, at);
	if (along <= (double)stop)
		return false;
	const double vx = (double)vel[0], vy = (double)vel[1];
	const double speed = sqrt(vx * vx + vy * vy) / 65536.0;	// units/tic
	const double k = (double)stop / along;
	const double t = (double)stop / speed;
	at[0] = origin[0] + (fixed_t)(((double)at[0] - (double)origin[0]) * k);
	at[1] = origin[1] + (fixed_t)(((double)at[1] - (double)origin[1]) * k);
	at[2] = (fixed_t)((double)origin[2] + (double)vel[2] * t + 0.5 * accelZ * t * t);
	return true;
}
