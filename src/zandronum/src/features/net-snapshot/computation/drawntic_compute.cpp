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

// [Kaori-Chani] Where a player was drawn at a tic, and in `slot` the tic whose record they were by:
// the one before's, for a tic of `ahead` that has it held. False where the tic isn't held.
static bool past_Drawn(const SnapPast& p, int tic, const SnapAhead& ahead, SnapPastPlace& out,
	int& slot)
{
	const bool bAhead = ComputeAheadIs(ahead, tic) && past_Held(p, tic - 1);
	slot = bAhead ? tic - 1 : tic;
	if (past_Held(p, slot) == false)
		return false;
	out = p.at[past_Slot(slot)];
	if (bAhead)
	{
		out.x = out.ahead[0];
		out.y = out.ahead[1];
		out.z = out.ahead[2];
	}
	return true;
}

// [Kaori-Chani] The newest tic a player was drawn at.
static int past_Top(const SnapPast& p, const SnapAhead& ahead)
{
	return p.newest + (ComputeAheadIs(ahead, p.newest + 1) ? 1 : 0);
}

// [Kaori-Chani] Whether the step from one record to another is drawn at once: only where a move was
// told, however far it goes, as a played player's slide does (ComputeSlideFrame's bAnyStep).
static bool past_Lands(const SnapPast& p, int from, int to)
{
	bool bLands = false;
	for (int tic = from + 1; tic <= to; ++tic)
		bLands = bLands || ComputePastLanded(p, tic);
	return bLands;
}

void ComputeAheadNote(SnapAhead& a, int tic)
{
	const int on = (a.bits != 0) ? tic - a.top : 0;
	if ((a.bits == 0) || (on > 0))
	{
		a.bits = (on < 32) ? (a.bits << on) | 1u : 1u;
		a.top = tic;
	}
	else if (on > -32)
		a.bits |= 1u << -on;
}

bool ComputeAheadIs(const SnapAhead& a, int tic)
{
	const int back = a.top - tic;
	return (back >= 0) && (back < 32) && (((a.bits >> back) & 1u) != 0);
}

WORD ComputeAheadWord(const SnapAhead& a, int echoTic)
{
	unsigned int word = 0;
	for (int k = 0; k < SNAP_AHEAD_TICS; ++k)
		word |= ComputeAheadIs(a, echoTic + 2 - k) ? (1u << k) : 0u;
	return (WORD)word;
}

SnapAhead ComputeAheadOf(int echoTic, WORD word)
{
	const SnapAhead a = { echoTic + 2, word };
	return a;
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
	const bool bTurned = p.bHave && ((p.at[past_Slot(p.newest)].hang != 0) != (at.hang != 0));
	const bool bLanded = at.bLanded || bTurned || (past_Held(p, tic) && slot.bLanded);
	p.bHave = true;
	p.newest = tic;
	p.tic[past_Slot(tic)] = tic;
	slot = at;
	slot.bLanded = bLanded;
	if (bLanded)
	{
		slot.ahead[0] = slot.x;
		slot.ahead[1] = slot.y;
		slot.ahead[2] = slot.z;
	}
}

fixed_t ComputePastHang(const SnapPastPlace& at, fixed_t height)
{
	return ((at.hang == 0) || at.bCorpse) ? at.hang : height;
}

fixed_t ComputePastHangAt(const SnapPast& p, int tic, fixed_t height)
{
	if (p.bHave == false)
		return 0;
	return ComputePastHang(p.at[past_Slot(past_Held(p, tic) ? tic : p.newest)], height);
}

bool ComputePastLanded(const SnapPast& p, int tic)
{
	return p.bHave && past_Held(p, tic) && p.at[past_Slot(tic)].bLanded;
}

bool ComputePastAt(const SnapPast& p, int tic16, SnapPastPlace& out, const SnapAhead& ahead)
{
	if ((p.bHave == false) || (tic16 < 0) || (tic16 > past_Top(p, ahead) * SNAP_DRAWN_STEPS))
		return false;
	int lo = tic16 / SNAP_DRAWN_STEPS, hi = lo + ((tic16 % SNAP_DRAWN_STEPS) ? 1 : 0);
	if (p.newest - hi >= SNAP_PAST_TICS)
		return false;
	SnapPastPlace a;
	int from = 0, to = 0;
	while (past_Drawn(p, hi, ahead, out, to) == false)
		++hi;
	while ((p.newest - lo < SNAP_PAST_TICS) && (past_Drawn(p, lo, ahead, a, from) == false))
		--lo;
	if (p.newest - lo >= SNAP_PAST_TICS)
		return false;
	if ((lo == hi) || past_Lands(p, from, to))
		return true;
	const double f = (double)(tic16 - lo * SNAP_DRAWN_STEPS)
		/ (double)((hi - lo) * SNAP_DRAWN_STEPS);
	out.x = a.x + (fixed_t)(((double)out.x - (double)a.x) * f);
	out.y = a.y + (fixed_t)(((double)out.y - (double)a.y) * f);
	out.z = a.z + (fixed_t)(((double)out.z - (double)a.z) * f);
	return true;
}

// [Kaori-Chani] How much nearer an older step must pass to be taken over a newer one, and a path by
// the player's own records over the one drawn ahead.
static const double kNearer = 1.0 / 4096.0;

// [Kaori-Chani] The tic a place falls on along one path, and how far off it is, in units squared.
static double drawn_Along(const SnapPast& p, const fixed_t at[3], const SnapAhead& ahead,
	SnapDrawnEntry& out)
{
	int hi = past_Top(p, ahead), to = 0, from = 0;
	SnapPastPlace a, b;
	past_Drawn(p, hi, ahead, b, to);
	const double first[3] = { (double)at[0] - (double)b.x, (double)at[1] - (double)b.y,
		(double)at[2] - (double)b.z };
	double best = (first[0] * first[0] + first[1] * first[1] + first[2] * first[2])
		/ (65536.0 * 65536.0);
	bool bStep = false;
	out.tic = (double)hi;
	out.step = 0.0;
	for (int tic = hi - 1; p.newest - tic <= SNAP_DRAWN_BACK; --tic)
	{
		if (past_Drawn(p, tic, ahead, a, from) == false)
			continue;
		if (past_Lands(p, from, to))
			break;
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
		if ((bStep == false) || (dist2 < best - kNearer))
		{
			best = dist2;
			out.tic = (double)tic + f * (double)(hi - tic);
			out.step = len / (double)(hi - tic);
		}
		bStep = true;
		hi = tic;
		b = a;
		to = from;
	}
	return best;
}

bool ComputeDrawnPlace(const SnapPast& p, const fixed_t at[3], SnapDrawnEntry& out,
	const SnapAhead& ahead)
{
	if (p.bHave == false)
		return false;
	out.past = &p;
	out.bOwnTics = false;
	for (int k = 0; k < 3; ++k)
		out.at[k] = at[k];
	const double off2 = drawn_Along(p, at, ahead, out);
	if ((ahead.bits == 0) || (off2 <= kNearer))
		return true;
	// [Kaori-Chani] Nobody but one who landed is drawn off the shared path by so much.
	SnapDrawnEntry own = out;
	if (drawn_Along(p, at, SnapAhead(), own) < off2 - kNearer)
	{
		out = own;
		out.bOwnTics = true;
	}
	return true;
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
	double lo = 0.0, hi = 0.0, best = 0.0;
	out = SnapDrawnFit();
	for (unsigned int k = 0; k < count; ++k)
	{
		if (e[k].step <= 0.0)
			continue;
		double most = 0.0;
		const double sum = drawn_Off(e, count, e[k].tic, most);
		const bool bFirst = (out.movers++ == 0);
		if (bFirst || (sum < best))
		{
			best = sum;
			out.tic = e[k].tic;
			out.offUnits = most;
		}
		lo = (bFirst || (e[k].tic < lo)) ? e[k].tic : lo;
		hi = (bFirst || (e[k].tic > hi)) ? e[k].tic : hi;
	}
	out.apart = hi - lo;
	return out.movers != 0;
}

// [Kaori-Chani] The steps back to a drawn tic from SNAP_DRAWN_AHEAD past the echo, as near as one
// comes, in the byte's reach or not.
static double drawn_Steps(int echoTic, double drawnTic)
{
	return floor(((double)echoTic - drawnTic) * (double)SNAP_DRAWN_STEPS
		+ (double)SNAP_DRAWN_AHEAD + 0.5);
}

BYTE ComputeDrawnByte(int echoTic, double drawnTic)
{
	const double steps = drawn_Steps(echoTic, drawnTic);
	const double most = (double)SNAP_DRAWN_MOST;
	return (BYTE)(1 + (int)((steps < 0.0) ? 0.0 : ((steps > most) ? most : steps)));
}

int ComputeDrawnBehind(BYTE told)
{
	return (told != 0) ? told - 1 - SNAP_DRAWN_AHEAD : 0;
}

bool ComputeDrawnTakes(unsigned int echoTic, int lastTic)
{
	return echoTic == (unsigned int)lastTic;
}

void ComputeOwnReset(SnapOwnPast& p)
{
	p.count = 0;
}

void ComputeOwnNote(SnapOwnPast& p, const fixed_t at[3])
{
	for (int k = SNAP_OWN_PLACES - 1; k > 0; --k)
		for (int a = 0; a < 3; ++a)
			p.at[k][a] = p.at[k - 1][a];
	for (int a = 0; a < 3; ++a)
		p.at[0][a] = at[a];
	p.count = (p.count < SNAP_OWN_PLACES) ? p.count + 1 : SNAP_OWN_PLACES;
}

int ComputeOwnReach(const SnapOwnPast& p)
{
	return (p.count > 1) ? (p.count - 1) * SNAP_DRAWN_STEPS : 0;
}

BYTE ComputeOwnByte(fixed_t back, int reach)
{
	const double steps = floor((double)back / 65536.0 * (double)SNAP_DRAWN_STEPS + 0.5);
	return (BYTE)((steps < 0.0) ? 0 : ((steps > (double)reach) ? reach : (int)steps));
}

BYTE ComputeOwnTaken(int told)
{
	return (BYTE)((told < 0) ? 0 : ((told > SNAP_OWN_MOST) ? SNAP_OWN_MOST : told));
}

bool ComputeOwnShift(const SnapOwnPast& p, int steps, fixed_t by[3])
{
	const int reach = ComputeOwnReach(p);
	const int back = (steps < reach) ? steps : reach;
	if (back <= 0)
		return false;
	const int whole = back / SNAP_DRAWN_STEPS, part = back % SNAP_DRAWN_STEPS;
	const double f = (double)part / (double)SNAP_DRAWN_STEPS;
	const fixed_t* const from = p.at[whole];
	const fixed_t* const to = p.at[(part != 0) ? whole + 1 : whole];
	bool bMoves = false;
	for (int a = 0; a < 3; ++a)
	{
		by[a] = (from[a] - p.at[0][a]) + (fixed_t)(((double)to[a] - (double)from[a]) * f);
		bMoves = bMoves || (by[a] != 0);
	}
	return bMoves;
}

// [Kaori-Chani] The units between where a player was drawn and where their history has them on the
// tic a byte tells; -1 where it doesn't reach.
static double drawn_ToldOff(const SnapDrawnEntry& e, int echoTic, BYTE told,
	const SnapAhead& ahead)
{
	SnapPastPlace at, drawn;
	if (ComputePastAt(*e.past, echoTic * SNAP_DRAWN_STEPS - ComputeDrawnBehind(told), at, ahead)
		== false)
		return -1.0;
	drawn.x = e.at[0];
	drawn.y = e.at[1];
	drawn.z = e.at[2];
	return past_Units(at, drawn);
}

SnapDrawnTold ComputeDrawnTell(int echoTic, double sharedTic, const SnapDrawnEntry* e,
	unsigned int count, const SnapAhead& ahead)
{
	SnapDrawnTold t = SnapDrawnTold();
	t.all = ComputeDrawnByte(echoTic, sharedTic);
	t.ahead = ComputeAheadWord(ahead, echoTic);
	const SnapAhead shared = ComputeAheadOf(echoTic, t.ahead);
	for (unsigned int k = 0; k < count; ++k)
	{
		const BYTE own = ComputeDrawnByte(echoTic, e[k].tic);
		if ((own == t.all) && (e[k].bOwnTics == false))
			continue;
		// [Kaori-Chani] Half a step of the byte, and a hair for the arithmetic.
		const double rounds = e[k].step / (double)(2 * SNAP_DRAWN_STEPS) + 1.0 / 1024.0;
		const double off = drawn_ToldOff(e[k], echoTic, t.all, shared);
		const SnapAhead theirs = e[k].bOwnTics ? SnapAhead() : shared;
		// [Kaori-Chani] A tic from before this client saw them may be a place the server has.
		if ((off < 0.0) || ((off > rounds) && (off > drawn_ToldOff(e[k], echoTic, own, theirs))))
		{
			t.own[e[k].player] = own;
			t.bOwnTics[e[k].player] = e[k].bOwnTics;
		}
	}
	return t;
}

BYTE ComputeDrawnToldOf(const SnapDrawnTold& t, int player)
{
	const bool bOwn = (player >= 0) && (player < SNAP_DRAWN_PLAYERS) && (t.own[player] != 0);
	return bOwn ? t.own[player] : t.all;
}

SnapAhead ComputeDrawnAheadOf(const SnapDrawnTold& t, int echoTic, int player)
{
	const bool bOwnTics = (player >= 0) && (player < SNAP_DRAWN_PLAYERS) && t.bOwnTics[player];
	return bOwnTics ? SnapAhead() : ComputeAheadOf(echoTic, t.ahead);
}

unsigned int ComputeDrawnOwn(const SnapDrawnTold& t)
{
	unsigned int count = 0;
	for (int p = 0; p < SNAP_DRAWN_PLAYERS; ++p)
		count += (t.own[p] != 0) ? 1 : 0;
	return count;
}

bool ComputeDrawnKeep(SnapDrawnTold& t, int shooter, int player, int told, bool bOwnTics)
{
	if ((player < 0) || (player >= SNAP_DRAWN_PLAYERS) || (player == shooter) || (told <= 0)
		|| (t.own[player] != 0))
		return false;
	t.own[player] = (BYTE)told;
	t.bOwnTics[player] = bOwnTics;
	return true;
}

void ComputeDrawnCount(SnapDrawnStats& s, const SnapDrawnFit& fit, int newestTic)
{
	++s.shown;
	s.behindSum += (double)newestTic - fit.tic;
	if (fit.movers < 2)
		return;
	++s.shared;
	s.apartSum += fit.apart;
	s.apartMax = (fit.apart > s.apartMax) ? fit.apart : s.apartMax;
	s.offMax = (fit.offUnits > s.offMax) ? fit.offUnits : s.offMax;
}

void ComputeDrawnCountTold(SnapDrawnStats& s, const SnapDrawnEntry* e, unsigned int count,
	int echoTic, const SnapDrawnTold& told)
{
	const unsigned int own = ComputeDrawnOwn(told);
	bool bMoving = false, bPast = false;
	double most = 0.0;
	for (unsigned int k = 0; k < count; ++k)
	{
		const double steps = drawn_Steps(echoTic, e[k].tic);
		const bool bReached = (steps >= 0.0) && (steps <= (double)SNAP_DRAWN_MOST);
		bMoving = bMoving || (e[k].step > 0.0);
		bPast = bPast || ((e[k].step > 0.0) && (bReached == false));
		const double off = drawn_ToldOff(e[k], echoTic, ComputeDrawnToldOf(told, e[k].player),
			ComputeDrawnAheadOf(told, echoTic, e[k].player));
		most = (off > most) ? off : most;
	}
	if ((bMoving == false) && (own == 0))
		return;
	++s.told;
	s.clamped += bPast ? 1 : 0;
	const int tic16 = echoTic * SNAP_DRAWN_STEPS - ComputeDrawnBehind(told.all);
	const SnapAhead ahead = ComputeAheadOf(echoTic, told.ahead);
	s.ahead += (ComputeAheadIs(ahead, tic16 / SNAP_DRAWN_STEPS)
		|| ComputeAheadIs(ahead, (tic16 + SNAP_DRAWN_STEPS - 1) / SNAP_DRAWN_STEPS)) ? 1 : 0;
	s.own += own;
	s.ownMax = (own > s.ownMax) ? own : s.ownMax;
	s.toldOffMax = (most > s.toldOffMax) ? most : s.toldOffMax;
}

void ComputeDrawnText(const SnapDrawnStats& s, char* text, unsigned int size)
{
	snprintf(text, size, "drawn players: %u commands with one moving, %.3f tics behind the newest"
		" snapshot on average | %u with two or more, %.3f tics apart on average and %.3f at most,"
		" one value %.2f u off at most | %u commands told it, with %.3f players told apart on"
		" average and %u at most, %u past the byte's reach, %u on a tic drawn ahead, %.2f u off at"
		" most as told", s.shown,
		s.shown ? s.behindSum / s.shown : 0.0, s.shared, s.shared ? s.apartSum / s.shared : 0.0,
		s.apartMax, s.offMax, s.told, s.told ? (double)s.own / s.told : 0.0, s.ownMax, s.clamped,
		s.ahead, s.toldOffMax);
}

fixed_t ComputeFrameBack(int commandTic, int frameTic, fixed_t frac)
{
	return (commandTic - frameTic + 1) * FRACUNIT - frac;
}

}} // namespace zx::netsnapshot
