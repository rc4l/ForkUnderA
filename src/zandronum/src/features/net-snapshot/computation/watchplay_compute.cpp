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

int ComputePlayNext(const SnapPlay& p, unsigned int ticRate)
{
	if (p.newest <= p.played)
		return p.played;
	const unsigned int left = (unsigned int)(p.newest - p.played) - 1;
	return p.played + (((left > 0) && zx::net::ComputeRunsSecondMoveCmd(left, p.steady, ticRate))
		? 2 : 1);
}

void ComputePlayTic(SnapPlay& p, int gametic, unsigned int ticRate)
{
	p.bSkips = false;
	if (p.bHave == false)
		return;
	p.steady = zx::netclient::ComputeConsistentArrivals(p.steady,
		(p.came != p.newest) ? gametic : gametic - 1, gametic);
	p.came = p.newest;
	p.played = ComputePlayNext(p, ticRate);
	if (p.newest - p.played > SNAP_PLAY_BACK)
	{
		p.played = p.newest - SNAP_PLAY_BACK;
		p.bSkips = true;
	}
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

bool ComputeWatchShown(const SnapWatch& w, SnapWatchRecord& out)
{
	if ((w.bHave == false) || w.bMoved)
		return false;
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
