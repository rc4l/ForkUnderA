// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: watchplay_compute.cpp
//
// Description: The watched player's records played one a tic. See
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

// [Kaori-Chani] The newest tic held past `from` that a teleport brought them to, or `from`.
static int watch_LastLanding(const SnapWatch& w, int from)
{
	for (int tic = w.newest; (tic > from) && (w.newest - tic < SNAP_WATCH_TICS); --tic)
	{
		const SnapWatchRecord* const p = watch_Held(w, tic);
		if ((p != NULL) && p->bLanded)
			return tic;
	}
	return from;
}

void ComputeWatchReset(SnapWatch& w, int player)
{
	w = SnapWatch();
	w.player = player;
	// [Kaori-Chani] A tic whose slot is another, so that none reads as held.
	for (int k = 0; k < SNAP_WATCH_TICS; ++k)
		w.at[k].tic = k + 1;
}

void ComputeWatchNote(SnapWatch& w, const SnapWatchRecord& r)
{
	if (w.bHave && (r.tic < w.newest))
		return;
	const SnapWatchRecord* const pWas = w.bHave ? watch_Held(w, r.tic) : NULL;
	const SnapWatchRecord was = (pWas != NULL) ? *pWas : SnapWatchRecord();
	SnapWatchRecord& now = w.at[watch_Slot(r.tic)];
	now = r;
	now.bLanded = r.bLanded || was.bLanded;
	if ((r.bView == false) && was.bView)
	{
		now.bView = true;
		now.view = was.view;
	}
	if (w.bHave == false)
		w.played = w.came = r.tic;
	w.bHave = true;
	w.newest = r.tic;
}

void ComputeWatchPlay(SnapWatch& w, int gametic, unsigned int ticRate)
{
	w.bLands = false;
	if (w.bHave == false)
		return;
	w.steady = zx::netclient::ComputeConsistentArrivals(w.steady,
		(w.came != w.newest) ? gametic : gametic - 1, gametic);
	w.came = w.newest;
	if (w.bMoved)
	{
		if (w.newest <= w.movedAt)
			return;
		w.bMoved = false;
		w.bLands = true;
		w.played = w.newest;
		return;
	}
	const int from = w.played;
	if (w.newest > w.played)
	{
		++w.played;
		const unsigned int left = (unsigned int)(w.newest - w.played);
		if ((left > 0) && zx::net::ComputeRunsSecondMoveCmd(left, w.steady, ticRate))
			++w.played;
	}
	if (w.newest - w.played >= SNAP_WATCH_TICS)
		w.played = w.newest - SNAP_WATCH_TICS + 1;
	// [Kaori-Chani] None from before a teleport is played once it is known.
	const int landed = watch_LastLanding(w, from);
	w.bLands = (landed > from);
	if (landed > w.played)
		w.played = landed;
}

void ComputeWatchClear(SnapWatch& w)
{
	w.played = w.newest;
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

bool ComputeWatchShown(const SnapWatch& w, SnapWatchRecord& out)
{
	if ((w.bHave == false) || w.bMoved)
		return false;
	const SnapWatchRecord* pNext = NULL;
	int tic = w.played;
	for (; (pNext == NULL) && (tic <= w.newest); ++tic)
		pNext = watch_Held(w, tic);
	if (pNext == NULL)
		return false;
	out = *pNext;
	if (pNext->tic == w.played)
		return true;
	const SnapWatchRecord* pLast = NULL;
	for (tic = w.played - 1; (pLast == NULL) && (w.newest - tic < SNAP_WATCH_TICS); --tic)
		pLast = watch_Held(w, tic);
	if (pLast == NULL)
		return true;
	const SnapWatchRecord next = out;
	out = *pLast;
	out.tic = w.played;
	out.bLanded = false;
	const double f = (double)(w.played - pLast->tic) / (double)(next.tic - pLast->tic);
	for (int a = 0; a < 3; ++a)
		out.at[a] = pLast->at[a]
			+ (fixed_t)(((double)next.at[a] - (double)pLast->at[a]) * f);
	out.angle = pLast->angle + (angle_t)(int)((double)(int)(next.angle - pLast->angle) * f);
	out.bView = pLast->bView && next.bView;
	if (out.bView)
	{
		out.view.pitch = watch_Between(pLast->view.pitch, next.view.pitch, f);
		out.view.viewZ = watch_Between(pLast->view.viewZ, next.view.viewZ, f);
		out.view.bob = watch_Between(pLast->view.bob, next.view.bob, f);
	}
	return true;
}

} } // namespace zx::netsnapshot
