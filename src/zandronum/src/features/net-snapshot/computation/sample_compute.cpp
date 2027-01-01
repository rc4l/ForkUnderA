// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: sample_compute.cpp
//
// Description: The client's sampler. See sample_compute.h.
//
//-----------------------------------------------------------------------------

#include <math.h>

#include "features/net-snapshot/computation/sample_compute.h"
#include "features/net-snapshot/computation/turn_compute.h"
#include "features/net-snapshot/computation/teleport_compute.h"

using namespace zx::netsnapshot;

void zx::netsnapshot::ComputePoseFromState(const SnapEntityState& st, SnapGhostPose& out)
{
	out.x = DequantPos(st.qx);
	out.y = DequantPos(st.qy);
	out.z = DequantPos(st.qz);
	out.vx = DequantVel(st.qvx);
	out.vy = DequantVel(st.qvy);
	out.vz = DequantVel(st.qvz);
	out.angle = DequantAngle(st.qangle);
	out.pitch = DequantPitch(st.qpitch);
}

// The clock model's date for a game tic.
static double sample_Date(const SnapClockModel& clock, int tic)
{
	return ComputeClockDate(clock.baseMS, clock.intercept, clock.slope, clock.baseTic, tic);
}

int zx::netsnapshot::ComputeAheadPose(const SnapSampleGhost& g, const SnapClockModel& clock,
	unsigned int renderMS, SnapGhostPose& out)
{
	const double now = (double)renderMS;
	unsigned int iNew = g.head, iOld = g.head;
	double dNew = sample_Date(clock, g.hist[iNew].posTic);
	for (unsigned int k = 1; k < g.count; ++k)
	{
		iOld = (iOld + CLENT_GHOST_HISTORY - 1) & CLENT_GHOST_HISTORY_MASK;
		if (g.hist[iOld].posTic >= g.hist[iNew].posTic)
			continue;		// the same position, carried by a later record
		const double dOld = sample_Date(clock, g.hist[iOld].posTic);
		if (dOld > now)
		{
			iNew = iOld;	// also after now: the pair is further back
			dNew = dOld;
			continue;
		}
		// [Kaori-Chani] A pair across a teleport is a jump, never flown between.
		if (ComputeTeleportSplits(g.haveTeleport, g.teleportTic, g.hist[iOld].posTic,
			g.hist[iNew].posTic))
		{
			return SNAP_AHEAD_JUMP;
		}

		const SnapEntityState& a = g.hist[iOld].state;
		const SnapEntityState& b = g.hist[iNew].state;
		const double ap[3] = { (double)DequantPos(a.qx), (double)DequantPos(a.qy),
			(double)DequantPos(a.qz) };
		const double bp[3] = { (double)DequantPos(b.qx), (double)DequantPos(b.qy),
			(double)DequantPos(b.qz) };
		const double av[3] = { (double)DequantVel(a.qvx), (double)DequantVel(a.qvy),
			(double)DequantVel(a.qvz) };
		const double bv[3] = { (double)DequantVel(b.qvx), (double)DequantVel(b.qvy),
			(double)DequantVel(b.qvz) };
		const double span = (double)(g.hist[iNew].posTic - g.hist[iOld].posTic);
		const double dx = bp[0] - ap[0], dy = bp[1] - ap[1], dz = bp[2] - ap[2];
		const double va = sqrt(av[0] * av[0] + av[1] * av[1] + av[2] * av[2]);
		const double vb = sqrt(bv[0] * bv[0] + bv[1] * bv[1] + bv[2] * bv[2]);
		if (ComputeFlightJoins(sqrt(dx * dx + dy * dy + dz * dz) / (double)FRACUNIT,
			va / (double)FRACUNIT, vb / (double)FRACUNIT, span) == false)
		{
			return SNAP_AHEAD_JUMP;
		}
		// Through both velocities: a gravity class is bridged up to
		// SNAP_BALLISTIC_MAX_TICS, and a straight line cuts across its arc.
		const double f = ComputeAheadFraction(dOld, dNew, now);
		out.x = (fixed_t)ComputeHermite(ap[0], av[0], bp[0], bv[0], span, f);
		out.y = (fixed_t)ComputeHermite(ap[1], av[1], bp[1], bv[1], span, f);
		out.z = (fixed_t)ComputeHermite(ap[2], av[2], bp[2], bv[2], span, f);
		return SNAP_AHEAD_INTERP;
	}
	return SNAP_AHEAD_FIRST;
}

bool zx::netsnapshot::ComputeFlightOver(bool bDied, int diedTic, int velTic, WORD misc)
{
	return bDied && (diedTic >= velTic) && MissileFlagged(misc);
}

void zx::netsnapshot::ComputeFlightEnds(SnapEntityState& st)
{
	st.misc &= (WORD)~(SNAP_MISC_BALLISTIC | SNAP_MISC_STEERING);
	st.qvx = st.qvy = st.qvz = 0;
	st.effects &= (BYTE)~PackEffects(SNAP_FX_ROCKET | SNAP_FX_GRENADE);
}

unsigned int zx::netsnapshot::ComputeMissileCapMS(int settingMS)
{
	const int leastMS = (SNAP_BALLISTIC_CARRY_TICS * 1000 + TICRATE - 1) / TICRATE;
	if (settingMS <= 0)
		return 0;
	return (unsigned int)((settingMS < leastMS) ? leastMS : settingMS);
}

unsigned int zx::netsnapshot::ComputeVelocityCapMS(bool bHoming, unsigned int missileCapMS)
{
	return (bHoming && (missileCapMS > CLENT_VELEXTRAP_MS)) ? missileCapMS : CLENT_VELEXTRAP_MS;
}

SnapSampleOut zx::netsnapshot::ComputeSample(const SnapSampleGhost& g, const SnapSampleContext& c,
	unsigned int renderMS, SnapGhostPose& out)
{
	SnapSampleOut o = { SNAP_SAMPLE_ABSENT, SNAP_AHEAD_NONE, false, SNAP_LAW_NONE, 0.0,
		false, false, false };

	// The newest state, extrapolated where motion is predictable.
	// [Kaori-Chani] Or as a death ended it, the ghost's own state left as the server's checksum has
	// it.
	SnapEntityState ended;
	if (g.bFlightOver)
	{
		ended = g.hist[g.head].state;
		ComputeFlightEnds(ended);
	}
	const SnapEntityState& newest = g.bFlightOver ? ended : g.hist[g.head].state;
	const unsigned int newestMS = g.hist[g.head].wallMS;
	// The ages' origins, dated by the clock model when on and trusted, a date
	// past renderMS holding the ghost there.
	const unsigned int newestAt = g.newestAt, posAt = g.posAt;
	const bool bDated = g.bDated;

	out.spriteframe = newest.spriteframe;
	out.renderstate = newest.renderstate;
	out.misc = newest.misc;
	out.effects = newest.effects;
	out.health = newest.health;
	out.tid = newest.tid;
	out.fuaIndex = FuaIndexOf(newest);
	out.sizeR = newest.sizeR;
	out.sizeH = newest.sizeH;
	out.floorclip = newest.floorclip;
	out.tics = newest.qtics;
	out.subPhase = newest.subPhase;
	out.subCarry = newest.subCarry;
	out.stateIdx = newest.qstate;
	out.eventSeq = g.eventSeq;
	out.extrapolated = false;
	out.dated = bDated;
	out.exCapMS = 0;
	out.exTurn = out.exTics = 0.0;

	// How stale this ghost is, which local animation is judged by.
	out.ageMS = (renderMS > newestAt) ? (renderMS - newestAt) : 0;
	out.arrivalAgeMS = (renderMS > newestMS) ? (renderMS - newestMS) : 0;
	out.posAheadMS = (g.posAt > renderMS) ? (g.posAt - renderMS) : 0;

	// The same age in tics, by subtraction, for local animation.
	out.ageTics = 0;
	if (c.bHaveServerTic && (c.newestServerTic > g.hist[g.head].serverTic))
		out.ageTics = (unsigned int)(c.newestServerTic - g.hist[g.head].serverTic);
	out.appearAgeTics = 0;
	if (c.bHaveServerTic && (c.newestGameTic > g.hist[g.head].appearTic))
		out.appearAgeTics = (unsigned int)(c.newestGameTic - g.hist[g.head].appearTic);
	out.appearToldTics = 0;
	if (c.bHaveServerTic && (c.newestGameTic > g.hist[g.head].appearToldTic))
		out.appearToldTics = (unsigned int)(c.newestGameTic - g.hist[g.head].appearToldTic);
	out.spawnAgeTics = 0;
	if (c.bHaveServerTic && (c.newestGameTic > g.spawnTic))
		out.spawnAgeTics = (unsigned int)(c.newestGameTic - g.spawnTic);
	out.serverTic = g.hist[g.head].serverTic;
	out.gameTic = g.hist[g.head].gameTic;
	out.posGapTics = 1;
	if (g.count >= 2)
	{
		const unsigned int iPrevPos = (g.head + CLENT_GHOST_HISTORY - 1) & CLENT_GHOST_HISTORY_MASK;
		const int gap = g.hist[g.head].posTic - g.hist[iPrevPos].posTic;
		if (gap > 1)
			out.posGapTics = (gap > 255) ? 255u : (unsigned int)gap;
	}
	const int newestPos = g.hist[g.head].posTic;
	out.teleportTic = g.teleportTic;
	out.teleported = ComputeTeleportReached(g.haveTeleport, g.teleportTic, newestPos);
	out.teleportStep = false;
	// [Kaori-Chani] The step is from the newest earlier position, as a later record may carry one.
	for (unsigned int k = 1, i = g.head; k < g.count; ++k)
	{
		i = (i + CLENT_GHOST_HISTORY - 1) & CLENT_GHOST_HISTORY_MASK;
		if (g.hist[i].posTic < newestPos)
		{
			out.teleportStep = ComputeTeleportSplits(g.haveTeleport, g.teleportTic,
				g.hist[i].posTic, newestPos);
			break;
		}
	}

	// Presence: a ghost is not drawn before the moment it entered.
	if (renderMS < g.enterMS)
		return o;

	// One sample: only the exits reading the wire velocity run, the rest
	// hold (heldnew).
	const bool bOneSample = (g.count < 2);

	// Velocity from the last two samples, since a walker reports none.
	double vx = 0.0, vy = 0.0, vz = 0.0;
	if (bOneSample == false)
	{
		const unsigned int iPrev = (g.head + CLENT_GHOST_HISTORY - 1) & CLENT_GHOST_HISTORY_MASK;
		const SnapEntityState & prev = g.hist[iPrev].state;
		const unsigned int prevMS = g.hist[iPrev].wallMS;
		if (newestMS > prevMS)
		{
			const double spanTics = (double)(newestMS - prevMS) * (double)TICRATE / 1000.0;
			vx = ((double)DequantPos(newest.qx) - (double)DequantPos(prev.qx)) / spanTics;
			vy = ((double)DequantPos(newest.qy) - (double)DequantPos(prev.qy)) / spanTics;
			vz = ((double)DequantPos(newest.qz) - (double)DequantPos(prev.qz)) / spanTics;

		}
	}

	const unsigned int ageMS = out.ageMS;

	// The age of the position, which a withheld group sets apart from ageMS.
	const unsigned int posAgeMS = (renderMS > posAt) ? (renderMS - posAt) : 0;

	// Ballistic projectiles fly on their velocity, up to the cap.
	if (IsBallistic(newest.misc))
	{
		unsigned int dtMS = posAgeMS;

		// A position dated after now has not happened yet on the model's
		// timeline; drawn at once and then held, the ghost jumps and stalls.
		if (bDated && (posAt > renderMS))
		{
			ComputePoseFromState(newest, out);
			o.ahead = ComputeAheadPose(g, *c.clock, renderMS, out);
			if (o.ahead == SNAP_AHEAD_INTERP)
			{
				// On a path it took, so there is nothing to sweep (exCapMS 0); it
				// stays extrapolated for the smoothing and the floor clamp.
				out.extrapolated = true;
				out.ox = out.x;
				out.oy = out.y;
				out.oz = out.z;
				out.exAccelZ = 0.0;
				out.exCapMS = 0;
				o.exit = SNAP_SAMPLE_AHEAD;
				return o;
			}
		}

		const unsigned int capMS = c.missileCapMS;
		if (dtMS > capMS)
		{
			dtMS = capMS;
			o.bCapped = true;	// frozen at the cap: this is a visible halt
		}

		const double tics = (double)dtMS * (double)TICRATE / 1000.0;

		// Shared with the server's position suppression, which predicts it.
		double ex, ey, ez;
		// The measured acceleration, and zero for a constant-velocity missile
		// because nothing ever set it.
		double useAccel = IsGravBallistic(newest.misc) ? g.accelZ : 0.0;
		bool bLaw = false;
		if (IsGravBallistic(newest.misc))
		{
			// The law the server bridged it by, from the position's tic.
			double lawG = 0.0;
			bool bOldZ = false;
			if ((c.lawGravity != NULL) && c.lawGravity(newest.classId,
				DequantPos(newest.qx), DequantPos(newest.qy), lawG, bOldZ))
			{
				const double vz0 = (double)DequantVel(newest.qvz)
					- lawG * (double)(g.hist[g.head].posTic - g.velZTic);
				ExtrapLaw(newest, vz0, tics, lawG, bOldZ, ex, ey, ez);
				bLaw = true;
				o.law = SNAP_LAW_USED;
				o.lawG = lawG;
				useAccel = -lawG;
			}
			else
				o.law = SNAP_LAW_NOFN;
		}
		if (bLaw == false)
			ExtrapBallistic(newest, tics, ex, ey, ez, useAccel);
		ComputePoseFromState(newest, out);
		out.x = (fixed_t)ex;
		out.y = (fixed_t)ey;
		out.z = (fixed_t)ez;
		out.extrapolated = true;
		out.ox = DequantPos(newest.qx);
		out.oy = DequantPos(newest.qy);
		out.oz = DequantPos(newest.qz);
		out.exAccelZ = useAccel;
		out.exCapMS = capMS;
		o.exit = SNAP_SAMPLE_EXTRAP;
		return o;
	}

	// A ghost with a missile bit and a wire velocity is carried along it from its
	// newest record up to its cap (ComputeVelocityCapMS), and a body is held.
	if (g.bOther && ((newest.qvx | newest.qvy | newest.qvz) != 0)
		&& MissileFlagged(newest.misc))
	{
		const unsigned int capMS = ComputeVelocityCapMS(g.bHoming, c.missileCapMS);
		unsigned int dtMS = ageMS;
		if (dtMS > capMS)
		{
			dtMS = capMS;
			o.bVelCapped = true;
		}
		const double tics = (double)dtMS * (double)TICRATE / 1000.0;

		// The measured acceleration, only while moving in Z, so a ghost
		// sliding on a floor is not pulled into it.
		// [Kaori-Chani] A homing one's is its last turn, not a fall, so its z goes straight on.
		const double useAccel = ((newest.qvz != 0) && (g.bHoming == false)) ? g.accelZ : 0.0;
		double ex, ey, ez;
		ExtrapBallistic(newest, tics, ex, ey, ez, useAccel);
		ComputePoseFromState(newest, out);
		// >=: a late x/y group stamps posMS past the head's arrival.
		if (g.hist[g.head].posMS >= g.hist[g.head].wallMS)
		{
			out.x = (fixed_t)ex;
			out.y = (fixed_t)ey;
			out.ox = DequantPos(newest.qx);
			out.oy = DequantPos(newest.qy);
			out.oz = DequantPos(newest.qz);
			out.exAccelZ = useAccel;
			out.exCapMS = capMS;
			// [Kaori-Chani] A turning one's along its turn, its heading with it.
			if (g.turn != 0.0)
			{
				double tx = 0.0, ty = 0.0;
				ComputeTurnedBy((double)DequantVel(newest.qvx), (double)DequantVel(newest.qvy),
					g.turn, tics, tx, ty);
				out.x = out.ox + (fixed_t)tx;
				out.y = out.oy + (fixed_t)ty;
				out.angle += ComputeTurnedAngle(g.turn, tics);
				out.exTurn = g.turn;
				out.exTics = tics;
			}
		}
		else
		{
			// x/y from the record that carried them over the x/y clock, clamped
			// per axis to that record's rounding cell.
			unsigned int xyMS = posAgeMS;
			if (xyMS > capMS)
				xyMS = capMS;
			const double xyTics = (double)xyMS * (double)TICRATE / 1000.0;
			const double half = (double)(FRACUNIT / 2);
			const double cx = (double)DequantPos(newest.qx);
			const double cy = (double)DequantPos(newest.qy);
			double fx = cx + (double)DequantVel(newest.qvx) * xyTics;
			double fy = cy + (double)DequantVel(newest.qvy) * xyTics;
			bool bEdge = false;
			if (fx > cx + half)			{ fx = cx + half; bEdge = true; }
			else if (fx < cx - half)	{ fx = cx - half; bEdge = true; }
			if (fy > cy + half)			{ fy = cy + half; bEdge = true; }
			else if (fy < cy - half)	{ fy = cy - half; bEdge = true; }
			out.x = (fixed_t)fx;
			out.y = (fixed_t)fy;
			o.bVelCell = true;
			o.bVelCellEdge = bEdge;
		}
		out.z = (fixed_t)ez;
		out.extrapolated = true;
		o.exit = SNAP_SAMPLE_EXTRAPVEL;
		return o;
	}

	if (bOneSample)
	{
		ComputePoseFromState(newest, out);
		o.exit = SNAP_SAMPLE_HELDNEW;
		return o;
	}

	// [Doruk-Aksoy] A thing a conveyor carries goes on at its rate between records, as held it stalled and jumped with each arrival.
	// [Kaori-Chani] Not one something rides, by its own count or the server's bit (v42), whose
	// stuck rider has no velocity and is held.
	double carryX = 0.0, carryY = 0.0;
	if (g.bOther && (g.bRidden == false) && ((newest.misc & SNAPMISC_RIDDEN) == 0)
		&& ((newest.qvx | newest.qvy) != 0)
		&& ComputeSteadyRate(g, carryX, carryY))
	{
		unsigned int dtMS = posAgeMS;
		if (dtMS > CLENT_VELEXTRAP_MS)
		{
			dtMS = CLENT_VELEXTRAP_MS;
			o.bVelCapped = true;
		}
		const double tics = (double)dtMS * (double)TICRATE / 1000.0;
		ComputePoseFromState(newest, out);
		out.x = (fixed_t)((double)DequantPos(newest.qx) + carryX * tics);
		out.y = (fixed_t)((double)DequantPos(newest.qy) + carryY * tics);
		o.exit = SNAP_SAMPLE_CARRIED;
		return o;
	}

	// Everything else holds at its newest record, moving ones counted apart.
	o.exit = ((vx != 0.0) || (vy != 0.0) || (vz != 0.0)) ? SNAP_SAMPLE_HELDMOVE : SNAP_SAMPLE_HELD;
	ComputePoseFromState(newest, out);
	return o;
}

bool zx::netsnapshot::ComputeSampleRunsPast(int exit)
{
	return (exit == SNAP_SAMPLE_EXTRAP) || (exit == SNAP_SAMPLE_EXTRAPVEL)
		|| (exit == SNAP_SAMPLE_CARRIED);
}

bool zx::netsnapshot::ComputeHeldSampleKeeps(int exit, unsigned int atMS, unsigned int enterMS)
{
	const bool bHeld = (exit == SNAP_SAMPLE_HELD) || (exit == SNAP_SAMPLE_HELDMOVE)
		|| (exit == SNAP_SAMPLE_HELDNEW);
	return bHeld && (atMS >= enterMS);
}

bool zx::netsnapshot::ComputeSteadyRate(const SnapSampleGhost& g, double& vx, double& vy)
{
	if (g.count < 3)
		return false;
	const SnapGhostSample & a = g.hist[g.head];
	const SnapGhostSample & b = g.hist[(g.head + CLENT_GHOST_HISTORY - 1) & CLENT_GHOST_HISTORY_MASK];
	const SnapGhostSample & c = g.hist[(g.head + CLENT_GHOST_HISTORY - 2) & CLENT_GHOST_HISTORY_MASK];
	if ((a.posTic <= b.posTic) || (b.posTic <= c.posTic))
		return false;
	const double span = (double)(a.posTic - c.posTic);
	vx = ((double)DequantPos(a.state.qx) - (double)DequantPos(c.state.qx)) / span;
	vy = ((double)DequantPos(a.state.qy) - (double)DequantPos(c.state.qy)) / span;
	if ((vx == 0.0) && (vy == 0.0))
		return false;
	// [Doruk-Aksoy] The middle record within a rounding quantum of the line, which a turn, a stop or friction's slowing misses.
	const double mid = (double)(b.posTic - c.posTic);
	const double offX = (double)DequantPos(b.state.qx) - ((double)DequantPos(c.state.qx) + vx * mid);
	const double offY = (double)DequantPos(b.state.qy) - ((double)DequantPos(c.state.qy) + vy * mid);
	return (fabs(offX) <= (double)FRACUNIT) && (fabs(offY) <= (double)FRACUNIT);
}

double zx::netsnapshot::ComputeAheadFraction(double olderDate, double newerDate, double now)
{
	if (newerDate <= olderDate)
		return 1.0;
	const double f = (now - olderDate) / (newerDate - olderDate);
	return (f < 0.0) ? 0.0 : ((f > 1.0) ? 1.0 : f);
}

double zx::netsnapshot::ComputeHermite(double p0, double v0, double p1, double v1, double spanTics, double f)
{
	const double f2 = f * f, f3 = f2 * f;
	return (2.0 * f3 - 3.0 * f2 + 1.0) * p0 + (f3 - 2.0 * f2 + f) * spanTics * v0
		+ (3.0 * f2 - 2.0 * f3) * p1 + (f3 - f2) * spanTics * v1;
}

bool zx::netsnapshot::ComputeFlightJoins(double dist, double speedA, double speedB, double spanTics)
{
	const double fast = (speedA > speedB) ? speedA : speedB;
	return dist <= (2.0 * fast * spanTics + 32.0);
}

int zx::netsnapshot::ComputeTicBucket(int tics)
{
	return (tics < 4) ? 0 : (tics < 9) ? 1 : (tics < 18) ? 2 : (tics < 36) ? 3 : 4;
}

fixed_t zx::netsnapshot::ComputeHeldVelocity(fixed_t held, fixed_t wire)
{
	return (QuantVel(held) == QuantVel(wire)) ? held : wire;
}

fixed_t zx::netsnapshot::ComputePawnVelocity(fixed_t held, fixed_t wire)
{
	return (QuantVel(wire) == 0) ? wire : ComputeHeldVelocity(held, wire);
}

// [Kaori-Chani] `f` tics of `span` from a to b, in the raw values, as a record's units are whole.
static fixed_t sample_Between(fixed_t a, fixed_t b, long long f, long long span)
{
	return (fixed_t)((long long)a + (((long long)b - (long long)a) * f) / span);
}

// [Kaori-Chani] The last tic a record says its actor was at its place: its own, as it would bring a
// changed place, but for a missile, whose client works a place left out of it out for itself.
static int sample_PlaceTic(const SnapGhostSample& s)
{
	return (MissileFlagged(s.state.misc) || (s.gameTic < s.posTic)) ? s.posTic : s.gameTic;
}

// [Kaori-Chani] The last tic from `from` to before `to` on which one at rest surely hadn't moved,
// as its whole frame told no new place; a mover's can wait its turn, or be left to the client.
static int sample_StoodTo(const SnapHeard* pHeard, const SnapGhostPose& was, int from, int to)
{
	if ((pHeard == NULL) || (was.vx != 0) || (was.vy != 0) || (was.vz != 0))
		return from;
	int tic = to - 1;
	while ((tic > from) && (ComputeHeardWhole(*pHeard, tic) == false))
		--tic;
	return tic;
}

DWORD zx::netsnapshot::ComputeLateShown(DWORD groups, int recTic, int eventTic)
{
	return (recTic < eventTic) ? (groups & ~(DWORD)(SNAPGRP_POS | SNAPGRP_POSZ)) : groups;
}

int zx::netsnapshot::ComputeDeadPlaceTic(bool bWasMissile, const SnapEntityState& now, int deadTic,
	int posTic, int tic)
{
	const bool bStopped = bWasMissile && (MissileFlagged(now.misc) == false) && (now.qvx == 0)
		&& (now.qvy == 0) && (now.qvz == 0);
	return (bStopped && (tic >= deadTic) && (tic < posTic)) ? posTic : tic;
}

bool zx::netsnapshot::ComputeGhostPathAt(const SnapSampleGhost& g, const SnapHeard* pHeard,
	int tic, fixed_t& x, fixed_t& y, fixed_t& z, SnapLawGravity lawGravity)
{
	if (g.count == 0)
		return false;
	const SnapGhostSample* pNew = &g.hist[g.head];
	SnapGhostPose at, was;
	ComputePoseFromState(pNew->state, at);
	for (unsigned int k = 1; (k < g.count) && (tic < pNew->posTic); ++k)
	{
		const SnapGhostSample& s = g.hist[(g.head + CLENT_GHOST_HISTORY - k)
			& CLENT_GHOST_HISTORY_MASK];
		// [Kaori-Chani] A record that brought no position holds the newer one's.
		if (s.posTic >= pNew->posTic)
			continue;
		ComputePoseFromState(s.state, was);
		if (tic >= s.posTic)
		{
			const int placed = ComputePlacedTic(s);
			if (g.haveLead && (pNew->posTic == g.leadTo) && (tic > placed) && MissileFlagged(s.state.misc))
			{
				double lead[3];
				ComputeLead(s.state, tic - placed, placed - g.leadVelTic, lawGravity, lead);
				x = (fixed_t)lead[0];
				y = (fixed_t)lead[1];
				z = (fixed_t)lead[2];
				return true;
			}
			if (ComputeTeleportSplits(g.haveTeleport, g.teleportTic, s.posTic, pNew->posTic))
			{
				const SnapGhostPose& side = (tic < g.teleportTic) ? was : at;
				x = side.x;
				y = side.y;
				z = side.z;
				return true;
			}
			const int told = sample_PlaceTic(s);
			const int stood = sample_StoodTo(pHeard, was,
				(told < pNew->posTic) ? told : pNew->posTic - 1, pNew->posTic);
			const long long span = pNew->posTic - stood, f = (tic > stood) ? tic - stood : 0;
			x = sample_Between(was.x, at.x, f, span);
			y = sample_Between(was.y, at.y, f, span);
			z = sample_Between(was.z, at.z, f, span);
			return true;
		}
		pNew = &s;
		at = was;
	}
	long long d = (long long)tic - pNew->posTic;
	if (d > 0)
	{
		const int told = sample_PlaceTic(*pNew);
		d = (g.bFlightOver || (tic < told)) ? 0 : (long long)tic - told;
	}
	x = (fixed_t)((long long)at.x + (long long)at.vx * d);
	y = (fixed_t)((long long)at.y + (long long)at.vy * d);
	z = (fixed_t)((long long)at.z + (long long)at.vz * d);
	return true;
}

int zx::netsnapshot::ComputePlacedTic(const SnapGhostSample& s)
{
	return (IsBallistic(s.state.misc) || (s.gameTic < s.posTic)) ? s.posTic : s.gameTic;
}

void zx::netsnapshot::ComputeLead(const SnapEntityState& s, int tics, int velTics, SnapLawGravity lawGravity, double* at)
{
	double g = 0.0;
	bool bOldZ = false;
	if (IsGravBallistic(s.misc) && (lawGravity != NULL)
		&& lawGravity(s.classId, DequantPos(s.qx), DequantPos(s.qy), g, bOldZ))
		ExtrapLaw(s, (double)DequantVel(s.qvz) - g * velTics, tics, g, bOldZ, at[0], at[1], at[2]);
	else
		ExtrapBallistic(s, tics, at[0], at[1], at[2]);
}

unsigned int zx::netsnapshot::ComputeAngleRecord(const SnapGhostSample* hist, unsigned int head, unsigned int count, int tic)
{
	unsigned int at = head;
	for (unsigned int k = 1; (k < count) && (hist[at].angleTic > tic + 1); ++k)
		at = (at + CLENT_GHOST_HISTORY - 1) & CLENT_GHOST_HISTORY_MASK;
	return at;
}
