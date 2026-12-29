// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida
//
// Description: A homing missile's turn. See turn_compute.h.
//

#include <limits.h>
#include <math.h>

#include "features/net-snapshot/computation/turn_compute.h"

static const double TURN_PI = 3.14159265358979323846;
static const double TURN_MOST = TURN_PI / 4.0;			// a step past it is no turn
static const double TURN_LEAST = TURN_PI / 1800.0;		// a rate under it, 0.1 degrees, is none

void zx::netsnapshot::ComputeTurnTake(SnapTurnLog& log, SWORD vx, SWORD vy, int gameTic)
{
	const double wx = log.vx, wy = log.vy, nx = vx, ny = vy;
	const bool bMoved = log.bTold && ((log.vx != 0) || (log.vy != 0));
	log.vx = vx;
	log.vy = vy;
	log.bTold = true;
	if ((bMoved == false) || ((vx == 0) && (vy == 0)))
	{
		log.count = 0;
		return;
	}
	const double by = atan2(wx * ny - wy * nx, wx * nx + wy * ny);
	if (fabs(by) > TURN_MOST)
	{
		log.count = 0;
		return;
	}
	if (by == 0.0)
		return;
	log.head = (BYTE)((log.head + 1) % SNAP_TURN_TICS);
	log.tic[log.head] = gameTic;
	log.by[log.head] = (float)by;
	if (log.count < SNAP_TURN_TICS)
		++log.count;
}

double zx::netsnapshot::ComputeTurnRate(const SnapTurnLog& log, int nowTic)
{
	double sum = 0.0;
	int left = 0, right = 0;
	for (int k = 0; k < (int)log.count; ++k)
	{
		const int i = (log.head + SNAP_TURN_TICS - k) % SNAP_TURN_TICS;
		if (log.tic[i] <= nowTic - SNAP_TURN_TICS)
			break;
		sum += log.by[i];
		++((log.by[i] > 0.0f) ? left : right);
	}
	const double rate = sum / SNAP_TURN_TICS;
	return ((((sum > 0.0) ? left : right) < 2) || (fabs(rate) < TURN_LEAST)) ? 0.0 : rate;
}

void zx::netsnapshot::ComputeTurnLeg(int j, int& from, int& to)
{
	const auto start = [](int k) { return (k < 3) ? k : 4 * (k - 2); };
	from = start(j);
	to = start(j + 1);
}

// [Kaori-Chani] (x, y) turned by the mean heading of a leg's tics: a server's missile moves, then
// turns, so the first tic past a record goes on the heading it told.
static void turn_LegHeading(double turn, int from, int to, double& x, double& y)
{
	const double a = turn * 0.5 * (double)(from + to - 1);
	const double c = cos(a), s = sin(a), wx = x;
	x = wx * c - y * s;
	y = wx * s + y * c;
}

void zx::netsnapshot::ComputeTurnedBy(double vx, double vy, double turn, double tics, double& x,
	double& y)
{
	x = vx * tics;
	y = vy * tics;
	if (turn == 0.0)
		return;
	x = y = 0.0;
	int from = 0, to = 0;
	for (int j = 0; (double)to < tics; ++j)
	{
		ComputeTurnLeg(j, from, to);
		const double run = ((tics < (double)to) ? tics : (double)to) - (double)from;
		double lx = vx, ly = vy;
		turn_LegHeading(turn, from, to, lx, ly);
		x += lx * run;
		y += ly * run;
	}
}

SnapLegWalk zx::netsnapshot::ComputeLegsOf(const SnapWallPath& p, double turn)
{
	const SnapLegWalk w = { p, turn, 0, p.ox, p.oy };
	return w;
}

bool zx::netsnapshot::ComputeNextLeg(SnapLegWalk& w, SnapPathLeg& leg)
{
	const SnapWallPath& p = w.whole;
	const int j = w.next++;
	leg.path = p;
	leg.from = 0.0;
	leg.fromTic = 0;
	leg.toTic = INT_MAX;
	if (w.turn == 0.0)
		return j == 0;
	ComputeTurnLeg(j, leg.fromTic, leg.toTic);
	leg.from = p.speed * (double)leg.fromTic;
	if (leg.from >= p.reach)
		return false;
	leg.path.ox = w.x;
	leg.path.oy = w.y;
	turn_LegHeading(w.turn, leg.fromTic, leg.toTic, leg.path.dx, leg.path.dy);
	const double end = p.speed * (double)leg.toTic;
	if (end >= p.reach)
		leg.toTic = INT_MAX;
	leg.path.reach = ((end < p.reach) ? end : p.reach) - leg.from;
	leg.path.traceLen = leg.path.reach + (p.traceLen - p.reach);
	w.x += leg.path.dx * leg.path.reach;
	w.y += leg.path.dy * leg.path.reach;
	return true;
}

SnapWallPath zx::netsnapshot::ComputeLegBack(const SnapPathLeg& leg)
{
	SnapWallPath back = leg.path;
	back.ox -= back.dx * leg.from;
	back.oy -= back.dy * leg.from;
	back.reach += leg.from;
	back.traceLen += leg.from;
	return back;
}

double zx::netsnapshot::ComputeTurnedAlong(const SnapWallPath& p, double turn, double x, double y)
{
	double along = 0.0, nearest = 1e30;
	SnapLegWalk w = ComputeLegsOf(p, turn);
	SnapPathLeg leg;
	while (ComputeNextLeg(w, leg))
	{
		const SnapWallPath& q = leg.path;
		double s = (x - q.ox) * q.dx + (y - q.oy) * q.dy;
		s = (s < 0.0) ? 0.0 : ((s > q.reach) ? q.reach : s);
		const double ex = q.ox + q.dx * s - x, ey = q.oy + q.dy * s - y;
		const double off = ex * ex + ey * ey;
		if (off < nearest)
		{
			nearest = off;
			along = leg.from + s;
		}
	}
	return along;
}

angle_t zx::netsnapshot::ComputeTurnedAngle(double turn, double tics)
{
	return (angle_t)(SQWORD)(turn * tics / TURN_PI * 2147483648.0);
}

bool zx::netsnapshot::ComputeStartsInside(const SnapWallPath& p, double tx, double ty,
	double hitRadius)
{
	const double r = hitRadius + p.r;
	return (fabs(p.ox - tx) < r) && (fabs(p.oy - ty) < r);
}

bool zx::netsnapshot::ComputeTurnedClamp(float stop, const fixed_t origin[3], const fixed_t vel[3],
	double turn, double along, fixed_t at[3])
{
	if ((stop < 0.0f) || (along <= (double)stop))
		return false;
	const double vx = (double)vel[0], vy = (double)vel[1];
	const double t = (double)stop * 65536.0 / sqrt(vx * vx + vy * vy);
	double x = 0.0, y = 0.0;
	ComputeTurnedBy(vx, vy, turn, t, x, y);
	at[0] = origin[0] + (fixed_t)x;
	at[1] = origin[1] + (fixed_t)y;
	at[2] = origin[2] + (fixed_t)((double)vel[2] * t);
	return true;
}
