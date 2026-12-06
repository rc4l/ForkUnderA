// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: missileprobe_compute.cpp
//
// Description: The missile probe's tracks, tests and lines. See the header.
//
//-----------------------------------------------------------------------------

#include <math.h>
#include <stdio.h>

#include "features/net-snapshot/format.h"		// SNAP_ENTER_VELFRAC_BYTES
#include "features/net-snapshot/computation/missileprobe_compute.h"

// [Kaori-Chani] One QuantVel step in 16.16 units, the least change a record can carry.
static const double PROBE_VEL_STEP = 16384.0;

static double probe_Avg(double sum, unsigned int n)
{
	return (n > 0) ? (sum / (double)n) : 0.0;
}

// [Kaori-Chani] A record's law bits against its class: gravity on none, or straight on gravity.
static int probe_Law(const SnapProbeRecord &r)
{
	if (r.gravBits && r.classNoGravity)
		return SNAPPROBE_LAW_GRAV;
	if (r.straightBits && (r.classNoGravity == false))
		return SNAPPROBE_LAW_STRAIGHT;
	return SNAPPROBE_LAW_AGREE;
}

// [Kaori-Chani] The early test's cases as the lines name them.
static const char *const g_probeEarly[SNAPPROBE_EARLIES] = {
	"held", "empty ring", "re-seeded", "explained", "untested", "unseen" };

int zx::netsnapshot::ComputeProbeEarlyCase(bool spawns, bool wireKnown, unsigned int count,
	bool restsAhead, bool resyncs, bool reachable)
{
	if (spawns == false)
		return SNAPPROBE_EARLY_HELD;
	if ((wireKnown == false) || restsAhead || resyncs || reachable)
		return SNAPPROBE_EARLY_EXPLAINED;
	return (count == 0) ? SNAPPROBE_EARLY_EMPTY : SNAPPROBE_EARLY_RESEEDED;
}

void zx::netsnapshot::ComputeProbeEarly(SnapProbeTrack &t, int earlyCase)
{
	if (t.early == SNAPPROBE_EARLY_UNSEEN)
		t.early = earlyCase;
}

bool zx::netsnapshot::ComputeProbeTurned(const fixed_t last[3], const fixed_t now[3], int tics,
	double lawG)
{
	const int dt = (tics > 0) ? tics : 1;
	const double wantZ = (double)last[2] - (lawG * (double)dt);
	return (fabs((double)now[0] - (double)last[0]) > PROBE_VEL_STEP)
		|| (fabs((double)now[1] - (double)last[1]) > PROBE_VEL_STEP)
		|| (fabs((double)now[2] - wantZ) > PROBE_VEL_STEP);
}

unsigned int zx::netsnapshot::ComputeProbeRecord(SnapProbeTrack &t, const SnapProbeRecord &r,
	SnapProbeTotals &tot)
{
	unsigned int bits = 0;
	const bool bMoving = (r.v[0] != 0) || (r.v[1] != 0) || (r.v[2] != 0);
	if (t.counted == false)
	{
		t.counted = true;
		++tot.gravMirrors;
	}
	if (r.offClassGravity && (t.offCounted == false))
	{
		t.offCounted = true;
		++tot.gravOffClass;
	}
	const int law = probe_Law(r);
	if ((law != SNAPPROBE_LAW_AGREE) && (t.lawCounted == false))
	{
		t.lawCounted = true;
		++tot.gravLawBits;
		if (law == SNAPPROBE_LAW_GRAV)
			++tot.gravLawGrav;
	}

	if (t.stopped == false)
	{
		if (bMoving)
		{
			if (t.moved && t.hasLast && ComputeProbeTurned(t.lastV, r.v, r.tic - t.lastTic, r.lawG))
			{
				bits |= SNAPPROBE_TURNED;
				++tot.turns;
				if (++t.turns == 1)
					++tot.turnMirrors;
			}
			else if (t.moved && r.hasDrawnOff)
			{
				// [Kaori-Chani] A flight's record, not a turn, read against where it was drawn.
				if (t.turns > 0)
				{
					++tot.turnN;
					tot.turnSum += r.drawnOff;
					if (r.drawnOff > tot.turnMax)
						tot.turnMax = r.drawnOff;
				}
				else
				{
					++tot.straightN;
					tot.straightSum += r.drawnOff;
				}
				if (r.offClassGravity)
				{
					++tot.offN;
					tot.offSum += r.drawnOff;
					if (r.drawnOff > tot.offMax)
						tot.offMax = r.drawnOff;
				}
				else
				{
					++tot.onN;
					tot.onSum += r.drawnOff;
					if (r.drawnOff > tot.onMax)
						tot.onMax = r.drawnOff;
				}
				// [Kaori-Chani] The flight up to this record was drawn by the last one's bits.
				++tot.lawN[t.lastLaw];
				tot.lawSum[t.lastLaw] += r.drawnOff;
				if (r.drawnOff > tot.lawMax[t.lastLaw])
					tot.lawMax[t.lastLaw] = r.drawnOff;
			}
			t.moved = true;
		}
		else if (t.moved)
		{
			t.stopped = true;
			t.stopTic = r.tic;
			t.stopClientTic = r.clientTic;
			bits |= SNAPPROBE_STOPPED;
		}
	}
	if (r.inDeath && (t.deathTic < 0))
	{
		t.deathTic = r.tic;
		t.deathClientTic = r.clientTic;
	}
	for (int k = 0; k < 3; ++k)
		t.lastV[k] = r.v[k];
	t.hasLast = true;
	t.lastTic = r.tic;
	t.lastLaw = law;
	return bits;
}

void zx::netsnapshot::ComputeProbeDeathSet(SnapProbeTrack &t, int route, int verdict)
{
	if (t.route != SNAPPROBE_ROUTE_NONE)
		return;
	t.route = route;
	t.verdict = verdict;
}

void zx::netsnapshot::ComputeProbeMissileClear(SnapProbeTrack &t, int tic)
{
	if (t.clearTic < 0)
		t.clearTic = tic;
}

bool zx::netsnapshot::ComputeProbeTrailSpawn(SnapProbeTrack &t, bool inDeath)
{
	if ((t.stopped == false) || inDeath)
		return false;
	++t.trail;
	return true;
}

bool zx::netsnapshot::ComputeProbeSettled(const SnapProbeTrack &t, int clientTic)
{
	return t.stopped && (clientTic - t.stopClientTic >= SNAP_PROBE_SETTLE_TICS);
}

bool zx::netsnapshot::ComputeProbeFinish(const SnapProbeTrack &t, SnapProbeTotals &tot)
{
	if (t.stopped == false)
		return false;
	bool bLine = false;
	++tot.stops;
	if (t.deathTic < 0)
	{
		++tot.deathNever;
		bLine = true;
	}
	else if (t.deathTic <= t.stopTic)
		++tot.deathWith;
	else
	{
		const unsigned int late = (unsigned int)(t.deathTic - t.stopTic);
		++tot.deathAfter;
		tot.afterSum += late;
		if (late > tot.afterMax)
			tot.afterMax = late;
		bLine = true;
	}
	++tot.route[t.route];
	++tot.verdict[t.verdict];
	if (t.clearTic < 0)
		++tot.clearNever;
	else if (t.clearTic == t.stopTic)
		++tot.clearWith;
	else if (t.clearTic < t.stopTic)
		++tot.clearBefore;
	else
		++tot.clearAfter;
	++tot.earlyStops[t.early];
	if (t.trail > 0)
	{
		++tot.trailMirrors;
		tot.trailSpawns += t.trail;
		++tot.earlyTrails[t.early];
		tot.earlySpawns[t.early] += t.trail;
		bLine = true;
	}
	return bLine;
}

void zx::netsnapshot::ComputeProbeDrawnKeep(SnapProbeDrawn *drawn, unsigned int &n,
	const SnapProbeDrawn &d)
{
	if ((n > 0) && (d.tic - drawn[n - 1].tic < 0.5))
	{
		drawn[n - 1] = d;
		return;
	}
	if (n == SNAP_PROBE_DRAWN)
	{
		for (unsigned int k = 0; k + 1 < SNAP_PROBE_DRAWN; ++k)
			drawn[k] = drawn[k + 1];
		--n;
	}
	drawn[n++] = d;
}

bool zx::netsnapshot::ComputeProbeDrawnOff(const SnapProbeDrawn *drawn, unsigned int n, int tic,
	fixed_t x, fixed_t y, fixed_t z, double &off)
{
	const SnapProbeDrawn *pBefore = NULL, *pAfter = NULL;
	for (unsigned int i = 0; i < n; ++i)
	{
		const SnapProbeDrawn &d = drawn[i];
		if ((d.tic <= (double)tic) && ((pBefore == NULL) || (d.tic > pBefore->tic)))
			pBefore = &d;
		if ((d.tic >= (double)tic) && ((pAfter == NULL) || (d.tic < pAfter->tic)))
			pAfter = &d;
	}
	double px, py, pz;
	if ((pBefore != NULL) && (pAfter != NULL) && (pAfter->tic - pBefore->tic <= 2.0))
	{
		const double span = pAfter->tic - pBefore->tic;
		const double f = (span > 0.0) ? (((double)tic - pBefore->tic) / span) : 0.0;
		px = (double)pBefore->x + ((double)pAfter->x - (double)pBefore->x) * f;
		py = (double)pBefore->y + ((double)pAfter->y - (double)pBefore->y) * f;
		pz = (double)pBefore->z + ((double)pAfter->z - (double)pBefore->z) * f;
	}
	else
	{
		// [Kaori-Chani] No pair around it, so the nearer of the two, if it is within a tic.
		const SnapProbeDrawn *pNear = pBefore;
		if ((pAfter != NULL) && ((pNear == NULL)
			|| (pAfter->tic - (double)tic < (double)tic - pNear->tic)))
			pNear = pAfter;
		if ((pNear == NULL) || (fabs(pNear->tic - (double)tic) > 1.0))
			return false;
		px = (double)pNear->x;
		py = (double)pNear->y;
		pz = (double)pNear->z;
	}
	const double dx = px - (double)x, dy = py - (double)y, dz = pz - (double)z;
	off = sqrt(dx * dx + dy * dy + dz * dz) / 65536.0;
	return true;
}

int zx::netsnapshot::ComputeFlightTurn(SnapTurnTrack &t, fixed_t vx, fixed_t vy, fixed_t vz)
{
	if ((vx == 0) && (vy == 0) && (vz == 0))
	{
		t.hasLast = false;
		t.hasDVelZ = false;
		return SNAPTURN_NONE;
	}
	if (t.hasLast == false)
	{
		t.hasLast = true;
		t.hasDVelZ = false;
		t.lastV[0] = vx;
		t.lastV[1] = vy;
		t.lastV[2] = vz;
		return SNAPTURN_NONE;
	}
	const fixed_t dvz = vz - t.lastV[2];
	const bool bTurned = (vx != t.lastV[0]) || (vy != t.lastV[1])
		|| (t.hasDVelZ && (dvz != t.lastDVelZ));
	t.lastV[0] = vx;
	t.lastV[1] = vy;
	t.lastV[2] = vz;
	// [Kaori-Chani] A turn forgets the steady Z change, so a bounce counts once and not twice.
	t.hasDVelZ = (bTurned == false);
	t.lastDVelZ = dvz;
	if (bTurned == false)
		return SNAPTURN_NONE;
	if (t.turned)
		return SNAPTURN_TURN;
	t.turned = true;
	return SNAPTURN_FIRST;
}

void zx::netsnapshot::ComputeProbeStopsText(const SnapProbeTotals &tot, const char *top,
	char *text, unsigned int size)
{
	char early[320];
	int at = 0;
	for (int k = 0; k < SNAPPROBE_EARLIES; ++k)
		at += snprintf(early + at, sizeof(early) - at, "%s %s %u/%u/%u", (k == 0) ? "" : ",",
			g_probeEarly[k], tot.earlyStops[k], tot.earlyTrails[k], tot.earlySpawns[k]);
	snprintf(text, size, "[snap] missile stops: %u | Death with the stop %u, after it %u"
		" (avg %.1f, max %u tics), never %u | by event %u, record %u, hard resync %u, unset %u"
		" | verdict jump %u, seed %u, resync %u, behind %u, undecided %u, hard %u, unnamed %u"
		" | MF_MISSILE clear with the stop %u, before %u, after %u, never %u"
		" | trail at the stop %u mirrors, %u spawns | early test at Death, stops/trailing/spawns:%s"
		" | top:%s",
		tot.stops, tot.deathWith, tot.deathAfter, probe_Avg((double)tot.afterSum, tot.deathAfter),
		tot.afterMax, tot.deathNever, tot.route[SNAPPROBE_ROUTE_EVENT],
		tot.route[SNAPPROBE_ROUTE_RECORD], tot.route[SNAPPROBE_ROUTE_HARD],
		tot.route[SNAPPROBE_ROUTE_NONE], tot.verdict[SNAPPROBE_V_JUMP],
		tot.verdict[SNAPPROBE_V_SEED], tot.verdict[SNAPPROBE_V_RESYNC],
		tot.verdict[SNAPPROBE_V_BEHIND], tot.verdict[SNAPPROBE_V_UNDECIDED],
		tot.verdict[SNAPPROBE_V_HARD], tot.verdict[SNAPPROBE_V_UNNAMED], tot.clearWith,
		tot.clearBefore, tot.clearAfter, tot.clearNever, tot.trailMirrors, tot.trailSpawns, early,
		top);
}

void zx::netsnapshot::ComputeProbeStopText(const SnapProbeTrack &t, unsigned int id,
	const char *cls, char *text, unsigned int size)
{
	static const char *const routes[SNAPPROBE_ROUTES] = {
		"not set on the mirror", "by event", "by record", "by hard resync" };
	static const char *const verdicts[SNAPPROBE_VERDICTS] = {
		"none", "jump", "seed", "resync", "behind", "undecided", "hard", "unnamed" };
	char death[96], clear[48], age[32];
	if (t.deathTic < 0)
		snprintf(death, sizeof(death), "no Death");
	else
		snprintf(death, sizeof(death), "Death tic %d client tic %d, %s, verdict %s", t.deathTic,
			t.deathClientTic, routes[t.route], verdicts[t.verdict]);
	if (t.clearTic < 0)
		snprintf(clear, sizeof(clear), "MF_MISSILE never clear");
	else
		snprintf(clear, sizeof(clear), "MF_MISSILE clear tic %d", t.clearTic);
	if (t.bornClientTic < 0)
		snprintf(age, sizeof(age), "unknown");
	else
		snprintf(age, sizeof(age), "%d client tics", t.stopClientTic - t.bornClientTic);
	snprintf(text, size, "[snap] missile stop %u %s: zero vel tic %d client tic %d | %s | %s"
		" | trail %u spawns | early test %s | age at the stop %s", id, cls, t.stopTic,
		t.stopClientTic, death, clear, t.trail, g_probeEarly[t.early], age);
}

void zx::netsnapshot::ComputeProbeGravityText(const SnapProbeTotals &tot, const char *top,
	const char *lawTop, char *text, unsigned int size)
{
	const unsigned int a = SNAPPROBE_LAW_AGREE, g = SNAPPROBE_LAW_GRAV;
	const unsigned int s = SNAPPROBE_LAW_STRAIGHT;
	snprintf(text, size, "[snap] missile gravity: %u mirrors | props gravity off the class %u"
		" | law bits against the class's NOGRAVITY %u (gravity on none %u, straight on gravity %u)"
		" | drawn place off the server's at a fresh record: on-class avg %.1f max %.1f, off-class"
		" avg %.1f max %.1f units; by the bits before it, agreeing avg %.1f max %.1f, gravity on"
		" none avg %.1f max %.1f, straight on gravity avg %.1f max %.1f | top:%s | law top:%s",
		tot.gravMirrors, tot.gravOffClass, tot.gravLawBits, tot.gravLawGrav,
		tot.gravLawBits - tot.gravLawGrav, probe_Avg(tot.onSum, tot.onN), tot.onMax,
		probe_Avg(tot.offSum, tot.offN), tot.offMax, probe_Avg(tot.lawSum[a], tot.lawN[a]),
		tot.lawMax[a], probe_Avg(tot.lawSum[g], tot.lawN[g]), tot.lawMax[g],
		probe_Avg(tot.lawSum[s], tot.lawN[s]), tot.lawMax[s], top, lawTop);
}

void zx::netsnapshot::ComputeProbeSeekersText(const SnapProbeTotals &tot, const char *top,
	char *text, unsigned int size)
{
	snprintf(text, size, "[snap] missile seekers: %u mirrors turned in flight (%u turns)"
		" | drawn place off the server's at a fresh record after a turn: avg %.1f, max %.1f"
		" units, straight flight avg %.1f | top:%s", tot.turnMirrors, tot.turns,
		probe_Avg(tot.turnSum, tot.turnN), tot.turnMax, probe_Avg(tot.straightSum, tot.straightN),
		top);
}

void zx::netsnapshot::ComputeFlightTurnsText(unsigned int turns, unsigned int missiles,
	unsigned int tics, char *text, unsigned int size)
{
	snprintf(text, size, "[snap] missile turns: %u in flight on %u missiles over %u tics"
		" | remainders %u B each (SNAP_ENTER_VELFRAC_BYTES), %.1f KB before markers", turns,
		missiles, tics, (unsigned int)SNAP_ENTER_VELFRAC_BYTES,
		(double)turns * (double)SNAP_ENTER_VELFRAC_BYTES / 1024.0);
}
