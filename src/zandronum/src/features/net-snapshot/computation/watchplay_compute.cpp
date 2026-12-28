// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: watchplay_compute.cpp
//
// Description: The remote players' records, played on one shared tic. See
// watchplay_compute.h.
//
//-----------------------------------------------------------------------------

#include "features/net-client/computation/movedrain_compute.h"
#include "features/net-session/computation/movebuffer_compute.h"
#include "features/net-snapshot/computation/watchplay_compute.h"

namespace zx { namespace netsnapshot {

static unsigned int watch_Slot(int tic)
{
	return (unsigned int)tic % (unsigned int)SNAP_WATCH_TICS;
}

static const SnapWatchRecord* watch_Held(const SnapWatch& w, int tic)
{
	const SnapWatchRecord& r = w.at[watch_Slot(tic)];
	return (r.tic == tic) ? &r : NULL;
}

// [Kaori-Chani] The drop a tic at which PIT_FloorDrop lets go of what stood there, in 16.16 units.
static const double kDrop = 9.0 * 65536.0;

void ComputePlayNote(SnapPlay& p, int tic)
{
	if (p.bHave == false)
		p.newest = p.played = p.came = tic;
	else if (tic > p.newest)
		p.newest = tic;
	p.bHave = true;
}

SnapPlayStep ComputePlayNext(const SnapPlay& p, unsigned int ticRate)
{
	const int waits = p.newest - p.played;
	const bool bAhead = (p.lead == SNAP_PLAY_AHEAD);
	SnapPlayStep next = { p.played, SNAP_PLAY_AHEAD };
	if (waits <= 0)
		return next;
	next.played = p.played + 1;
	next.lead = (bAhead && (waits == 1)) ? SNAP_PLAY_AHEAD / 2 : 0;
	if ((p.lead != 0) && ((bAhead == false) || (waits == 1)))
		return next;
	// [Kaori-Chani] A place already drawn ahead isn't drawn over again by its own record.
	next.played += bAhead ? 1 : 0;
	const unsigned int left = (unsigned int)(p.newest - next.played);
	if ((left > 0) && zx::net::ComputeRunsSecondMoveCmd(left, p.steady, ticRate))
		++next.played;
	return next;
}

void ComputePlayTic(SnapPlay& p, int gametic, unsigned int ticRate)
{
	p.bSkips = false;
	if (p.bHave == false)
		return;
	p.steady = zx::netclient::ComputeConsistentArrivals(p.steady,
		(p.came != p.newest) ? gametic : gametic - 1, gametic);
	p.came = p.newest;
	SnapPlayStep next = ComputePlayNext(p, ticRate);
	// [Kaori-Chani] The first is played as it comes, with nothing late yet.
	if (p.bPlayed == false)
		next.lead = 0;
	p.bPlayed = true;
	p.played = next.played;
	p.lead = next.lead;
	if (p.newest - p.played > SNAP_PLAY_BACK)
	{
		p.played = p.newest - SNAP_PLAY_BACK;
		p.lead = 0;
		p.bSkips = true;
	}
	if (p.lead != 0)
		ComputeAheadNote(p.ahead, p.played + 2);
}

double ComputePlayShown(const SnapPlay& p)
{
	return (double)(p.played + 1) + ((double)p.lead / (double)SNAP_PLAY_AHEAD);
}

void ComputePlayShownNote(SnapPlayShown& s, int gametic, double shown)
{
	const int k = gametic & (SNAP_PLAYS_KEPT - 1);
	s.bHave[k] = true;
	s.tic[k] = gametic;
	s.shown[k] = shown;
}

double ComputePlayShownAt(const SnapPlayShown& s, int tic, fixed_t frac, double none)
{
	const int now = (tic - 1) & (SNAP_PLAYS_KEPT - 1), was = (tic - 2) & (SNAP_PLAYS_KEPT - 1);
	if ((s.bHave[now] == false) || (s.tic[now] != tic - 1) || (s.bHave[was] == false)
		|| (s.tic[was] != tic - 2))
		return none;
	return s.shown[was] + ((s.shown[now] - s.shown[was]) * ((double)frac / 65536.0));
}

void ComputeWatchReset(SnapWatch& w)
{
	w = SnapWatch();
	// [Kaori-Chani] A tic whose slot is another, so that none reads as held.
	for (int k = 0; k < SNAP_WATCH_TICS; ++k)
		w.at[k].tic = k + 1;
}

void ComputeWatchNote(SnapWatch& w, const SnapWatchRecord& r, int last)
{
	if (w.bHave && (r.tic < w.newest))
		return;
	if ((w.bHave == false) || ((w.newest != last) && (w.newest != r.tic)))
	{
		ComputeWatchReset(w);
		w.from = r.tic;
		w.shown = r.tic - 1;
	}
	const SnapWatchRecord* const pWas = w.bHave ? watch_Held(w, r.tic) : NULL;
	const SnapWatchRecord was = (pWas != NULL) ? *pWas : SnapWatchRecord();
	SnapWatchRecord& now = w.at[watch_Slot(r.tic)];
	now = r;
	now.bLanded = r.bLanded || was.bLanded;
	if (now.bLanded)
	{
		for (int a = 0; a < 3; ++a)
			now.ahead[a] = now.at[a];
		now.bAheadStands = now.bStands;
	}
	if ((r.bView == false) && was.bView)
	{
		now.bView = true;
		now.view = was.view;
	}
	if (now.bLanded || (w.bMoved && (w.newest <= w.movedAt) && (r.tic > w.movedAt)))
		w.from = r.tic;
	w.bHave = true;
	w.newest = r.tic;
}

void ComputeWatchStep(SnapWatch& w, const SnapPlay& p)
{
	w.bLands = false;
	if ((w.bHave == false) || (w.bMoved && (w.newest <= w.movedAt)))
		return;
	const int was = w.shown;
	w.shown = (w.from > p.played) ? w.from : p.played;
	w.bLands = w.bMoved || p.bSkips || (w.from > was);
	w.lead = (w.shown == p.played) ? p.lead : 0;
	w.bLate = (w.from < p.played) && (p.lead != SNAP_PLAY_AHEAD)
		&& ComputeAheadIs(p.ahead, p.played + 1);
	w.bMoved = false;
}

void ComputeWatchMoved(SnapWatch& w)
{
	w.bMoved = w.bHave;
	w.movedAt = w.newest;
}

static int watch_Between(int a, int b, double f)
{
	return a + (int)(((double)b - (double)a) * f);
}

// [Kaori-Chani] The place their record two tics back has a player at, in place of or, by half,
// towards the one given.
static void watch_Ahead(const SnapWatchRecord& from, double f, SnapWatchRecord& out)
{
	for (int a = 0; a < 3; ++a)
		out.at[a] += (fixed_t)(((double)from.ahead[a] - (double)out.at[a]) * f);
	out.bStands = from.bAheadStands && (out.bStands || (f == 1.0));
	out.inset = from.inset;
}

static bool watch_Shown(const SnapWatch& w, SnapWatchRecord& out)
{
	const SnapWatchRecord* pNext = NULL;
	int tic = w.shown;
	for (; (pNext == NULL) && (tic <= w.newest); ++tic)
		pNext = watch_Held(w, tic);
	if (pNext == NULL)
		return false;
	out = *pNext;
	if (pNext->tic == w.shown)
		return true;
	const SnapWatchRecord* pLast = NULL;
	for (tic = w.shown - 1; (pLast == NULL) && (w.newest - tic < SNAP_WATCH_TICS); --tic)
		pLast = watch_Held(w, tic);
	if (pLast == NULL)
		return true;
	const SnapWatchRecord next = out;
	out = *pLast;
	out.tic = w.shown;
	out.bLanded = false;
	out.bStands = pLast->bStands && next.bStands;
	const double f = (double)(w.shown - pLast->tic) / (double)(next.tic - pLast->tic);
	for (int a = 0; a < 3; ++a)
	{
		out.at[a] = pLast->at[a]
			+ (fixed_t)(((double)next.at[a] - (double)pLast->at[a]) * f);
		out.told[a] = pLast->told[a]
			+ (fixed_t)(((double)next.told[a] - (double)pLast->told[a]) * f);
	}
	out.angle = pLast->angle + (angle_t)(int)((double)(int)(next.angle - pLast->angle) * f);
	out.pitch = pLast->pitch + (angle_t)(int)((double)(int)(next.pitch - pLast->pitch) * f);
	out.bView = pLast->bView && next.bView;
	if (out.bView)
	{
		out.view.pitch = watch_Between(pLast->view.pitch, next.view.pitch, f);
		out.view.viewZ = watch_Between(pLast->view.viewZ, next.view.viewZ, f);
		out.view.bob = watch_Between(pLast->view.bob, next.view.bob, f);
	}
	return true;
}

bool ComputeWatchShown(const SnapWatch& w, SnapWatchRecord& out)
{
	if ((w.bHave == false) || w.bMoved || (watch_Shown(w, out) == false))
		return false;
	const SnapWatchRecord* const pLast = w.bLate ? watch_Held(w, w.shown - 1) : NULL;
	const SnapWatchRecord own = out;
	if (pLast != NULL)
		watch_Ahead(*pLast, 1.0, out);
	if (w.lead != 0)
		watch_Ahead(own, (double)w.lead / (double)SNAP_PLAY_AHEAD, out);
	// [Kaori-Chani] Their view was told and shown a tic ago, and moves on with their feet.
	out.bView = out.bView && (w.lead != SNAP_PLAY_AHEAD);
	return true;
}

bool ComputeWatchNewest(const SnapWatch& w, SnapWatchRecord& out)
{
	if (w.bHave)
		out = w.at[watch_Slot(w.newest)];
	return w.bHave;
}

fixed_t ComputeWatchHeight(const SnapWatchRecord& r, fixed_t floorZ, int tics)
{
	const bool bCarries = r.bStands
		&& ((double)floorZ - (double)r.at[2] > -kDrop * (double)(tics + 1));
	return bCarries ? floorZ : r.at[2];
}

} } // namespace zx::netsnapshot
