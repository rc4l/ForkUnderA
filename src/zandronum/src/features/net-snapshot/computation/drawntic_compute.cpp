// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: drawntic_compute.cpp
//
// Description: Which tic a client's screen drew the others on. See
// drawntic_compute.h.
//
//-----------------------------------------------------------------------------

#include <math.h>
#include <stdio.h>

#include "features/net-snapshot/computation/drawntic_compute.h"
#include "features/net-snapshot/computation/smooth_compute.h"	// SNAP_SLIDE_SNAP_UNITS

namespace zx { namespace netsnapshot {

static int past_Slot(int tic)
{
	return (int)((unsigned int)tic & (unsigned int)(SNAP_PAST_TICS - 1));
}

static bool past_Held(const SnapPast& p, int tic)
{
	return p.tic[past_Slot(tic)] == tic;
}

static double past_Along(const SnapPastPlace& a, const SnapPastPlace& b, const double d[3])
{
	return ((double)b.x - (double)a.x) * d[0] + ((double)b.y - (double)a.y) * d[1]
		+ ((double)b.z - (double)a.z) * d[2];
}

// [Kaori-Chani] The units between two places.
static double past_Units(const SnapPastPlace& a, const SnapPastPlace& b)
{
	const double d[3] = { (double)b.x - (double)a.x, (double)b.y - (double)a.y,
		(double)b.z - (double)a.z };
	return sqrt(past_Along(a, b, d)) / 65536.0;
}

// [Kaori-Chani] Whether the step into `to` is drawn at once, by the smoothing's own limit.
static bool past_Lands(const SnapPast& p, int from, int to)
{
	const SnapPastPlace& b = p.at[past_Slot(to)];
	const int gap = (to - from > 4) ? 4 : to - from;
	return b.bLanded
		|| (past_Units(p.at[past_Slot(from)], b) > (double)(SNAP_SLIDE_SNAP_UNITS * gap));
}

void ComputePastReset(SnapPast& p)
{
	p.bHave = false;
	p.newest = 0;
	// [Kaori-Chani] A tic whose slot is another, so that none reads as held.
	for (int k = 0; k < SNAP_PAST_TICS; ++k)
		p.tic[k] = k + 1;
}

void ComputePastNote(SnapPast& p, int tic, const SnapPastPlace& at)
{
	if (p.bHave == false)
		ComputePastReset(p);
	else if (tic < p.newest)
		return;
	SnapPastPlace& slot = p.at[past_Slot(tic)];
	const bool bLanded = at.bLanded || (past_Held(p, tic) && slot.bLanded);
	p.bHave = true;
	p.newest = tic;
	p.tic[past_Slot(tic)] = tic;
	slot = at;
	slot.bLanded = bLanded;
}

bool ComputePastAt(const SnapPast& p, int tic16, SnapPastPlace& out)
{
	if ((p.bHave == false) || (tic16 < 0) || (tic16 > p.newest * SNAP_DRAWN_STEPS))
		return false;
	int lo = tic16 / SNAP_DRAWN_STEPS, hi = lo + ((tic16 % SNAP_DRAWN_STEPS) ? 1 : 0);
	if (p.newest - hi >= SNAP_PAST_TICS)
		return false;
	while (past_Held(p, hi) == false)
		++hi;
	while ((p.newest - lo < SNAP_PAST_TICS) && (past_Held(p, lo) == false))
		--lo;
	if (p.newest - lo >= SNAP_PAST_TICS)
		return false;
	const SnapPastPlace& a = p.at[past_Slot(lo)];
	out = p.at[past_Slot(hi)];
	if ((lo == hi) || past_Lands(p, lo, hi))
		return true;
	const double f = (double)(tic16 - lo * SNAP_DRAWN_STEPS)
		/ (double)((hi - lo) * SNAP_DRAWN_STEPS);
	out.x = a.x + (fixed_t)(((double)out.x - (double)a.x) * f);
	out.y = a.y + (fixed_t)(((double)out.y - (double)a.y) * f);
	out.z = a.z + (fixed_t)(((double)out.z - (double)a.z) * f);
	return true;
}

bool ComputeDrawnPlace(const SnapPast& p, const fixed_t at[3], SnapDrawnEntry& out)
{
	if (p.bHave == false)
		return false;
	// [Kaori-Chani] How much nearer an older step must pass to be taken over a newer one.
	const double nearer = 1.0 / 4096.0;
	double best = -1.0;
	out.tic = (double)p.newest;
	out.step = 0.0;
	int hi = p.newest;
	for (int tic = hi - 1; p.newest - tic <= SNAP_DRAWN_BACK; --tic)
	{
		if (past_Held(p, tic) == false)
			continue;
		if (past_Lands(p, tic, hi))
			break;
		const SnapPastPlace& a = p.at[past_Slot(tic)];
		const SnapPastPlace& b = p.at[past_Slot(hi)];
		const double len = past_Units(a, b);
		const double d[3] = { (double)at[0] - (double)a.x, (double)at[1] - (double)a.y,
			(double)at[2] - (double)a.z };
		double f = 1.0;
		if (len > 0.0)
		{
			f = past_Along(a, b, d) / (len * len * 65536.0 * 65536.0);
			f = (f < 0.0) ? 0.0 : ((f > 1.0) ? 1.0 : f);
		}
		const double off[3] = { d[0] - f * ((double)b.x - (double)a.x),
			d[1] - f * ((double)b.y - (double)a.y), d[2] - f * ((double)b.z - (double)a.z) };
		const double dist2 = (off[0] * off[0] + off[1] * off[1] + off[2] * off[2])
			/ (65536.0 * 65536.0);
		if ((best < 0.0) || (dist2 < best - nearer))
		{
			best = dist2;
			out.tic = (double)tic + f * (double)(hi - tic);
			out.step = len / (double)(hi - tic);
		}
		hi = tic;
	}
	return out.step > 0.0;
}

// [Kaori-Chani] The units one tic for all puts them off, in all and at the most.
static double drawn_Off(const SnapDrawnEntry* e, unsigned int count, double tic, double& most)
{
	double sum = 0.0;
	most = 0.0;
	for (unsigned int k = 0; k < count; ++k)
	{
		const double off = fabs(e[k].tic - tic) * e[k].step;
		sum += off;
		most = (off > most) ? off : most;
	}
	return sum;
}

bool ComputeDrawnFit(const SnapDrawnEntry* e, unsigned int count, SnapDrawnFit& out)
{
	if (count == 0)
		return false;
	double lo = e[0].tic, hi = e[0].tic;
	out.tic = e[0].tic;
	double best = drawn_Off(e, count, e[0].tic, out.offUnits);
	for (unsigned int k = 1; k < count; ++k)
	{
		double most = 0.0;
		const double sum = drawn_Off(e, count, e[k].tic, most);
		if (sum < best)
		{
			best = sum;
			out.tic = e[k].tic;
			out.offUnits = most;
		}
		lo = (e[k].tic < lo) ? e[k].tic : lo;
		hi = (e[k].tic > hi) ? e[k].tic : hi;
	}
	out.apart = hi - lo;
	return true;
}

// [Kaori-Chani] The steps back from the echo to a drawn tic, as near as one comes, in the byte's
// reach or not.
static double drawn_Steps(int echoTic, double drawnTic)
{
	return floor(((double)echoTic - drawnTic) * (double)SNAP_DRAWN_STEPS + 0.5);
}

BYTE ComputeDrawnByte(int echoTic, double drawnTic)
{
	const double steps = drawn_Steps(echoTic, drawnTic);
	const double most = (double)SNAP_DRAWN_MOST;
	return (BYTE)(1 + (int)((steps < 0.0) ? 0.0 : ((steps > most) ? most : steps)));
}

int ComputeDrawnBehind(BYTE told)
{
	return (told != 0) ? told - 1 : 0;
}

bool ComputeDrawnTakes(unsigned int echoTic, int lastTic)
{
	return echoTic == (unsigned int)lastTic;
}

void ComputeDrawnCount(SnapDrawnStats& s, const SnapDrawnFit& fit, unsigned int count,
	int newestTic)
{
	++s.fills;
	s.behindSum += (double)newestTic - fit.tic;
	if (count < 2)
		return;
	++s.shared;
	s.apartSum += fit.apart;
	s.apartMax = (fit.apart > s.apartMax) ? fit.apart : s.apartMax;
	s.offMax = (fit.offUnits > s.offMax) ? fit.offUnits : s.offMax;
}

void ComputeDrawnCountTold(SnapDrawnStats& s, const SnapDrawnEntry* e, unsigned int count,
	int echoTic, double drawnTic, BYTE told)
{
	if (count == 0)
		return;
	++s.told;
	const int behind = ComputeDrawnBehind(told);
	if (drawn_Steps(echoTic, drawnTic) != (double)behind)
		++s.clamped;
	double most = 0.0;
	drawn_Off(e, count, (double)echoTic - (double)behind / (double)SNAP_DRAWN_STEPS, most);
	s.toldOffMax = (most > s.toldOffMax) ? most : s.toldOffMax;
}

void ComputeDrawnText(const SnapDrawnStats& s, char* text, unsigned int size)
{
	snprintf(text, size, "drawn players: %u fills with one moving, %.3f tics behind the newest"
		" snapshot on average | %u with two or more, %.3f tics apart on average and %.3f at most,"
		" one value %.2f u off at most | %u commands told it, %u past the byte's reach, %.2f u off"
		" at most as told", s.fills, s.fills ? s.behindSum / s.fills : 0.0, s.shared,
		s.shared ? s.apartSum / s.shared : 0.0, s.apartMax, s.offMax, s.told, s.clamped,
		s.toldOffMax);
}

}} // namespace zx::netsnapshot
