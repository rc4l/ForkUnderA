// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: freeze_compute.cpp
//
// Description: Which tics a time freezer held the level on. See
// freeze_compute.h.
//
//-----------------------------------------------------------------------------

#include <stdlib.h>
#include "features/net-snapshot/computation/freeze_compute.h"

namespace zx { namespace netsnapshot {

static int freeze_Slot(int tic)
{
	return (int)((unsigned int)tic & (unsigned int)(SNAP_FREEZE_TICS - 1));
}

// [Kaori-Chani] Empty but for the tic before `tic`, which its count is taken from.
static void freeze_Start(SnapFreezeHist& h, int tic)
{
	h.bHave = true;
	h.first = tic;
	h.last = tic - 1;
	h.count[freeze_Slot(tic - 1)] = 0;
}

static void freeze_Push(SnapFreezeHist& h, bool bFrozen)
{
	const int was = h.count[freeze_Slot(h.last)];
	++h.last;
	h.count[freeze_Slot(h.last)] = was + (bFrozen ? 1 : 0);
	// [Kaori-Chani] The oldest slot is the tic before the first's, which its count is taken from.
	if (h.last - h.first > SNAP_FREEZE_TICS - 2)
		h.first = h.last - (SNAP_FREEZE_TICS - 2);
}

static bool freeze_Apart(const SnapFreezeHist& h, int tic)
{
	return (h.bHave == false) || (tic - h.last >= SNAP_FREEZE_TICS)
		|| (h.last - tic >= SNAP_FREEZE_TICS);
}

void ComputeFreezeReset(SnapFreezeHist& h)
{
	h.bHave = false;
}

bool ComputeFreezeFrozen(const SnapFreezeHist& h, int tic)
{
	if ((h.bHave == false) || (tic < h.first))
		return false;
	const int at = (tic > h.last) ? h.last : tic;
	return h.count[freeze_Slot(at)] != h.count[freeze_Slot(at - 1)];
}

int ComputeFreezeCount(const SnapFreezeHist& h, int from, int to)
{
	if ((h.bHave == false) || (to <= from))
		return 0;
	const int lo = (from < h.first - 1) ? h.first - 1 : from;
	const int hi = (to > h.last) ? h.last : to;
	const int held = (hi > lo) ? h.count[freeze_Slot(hi)] - h.count[freeze_Slot(lo)] : 0;
	const int known = (lo > h.last) ? lo : h.last;
	return held + (((to > known) && ComputeFreezeFrozen(h, h.last)) ? to - known : 0);
}

void ComputeFreezeNote(SnapFreezeHist& h, int tic, bool bFrozen)
{
	if (freeze_Apart(h, tic))
		freeze_Start(h, tic);
	const bool bWas = ComputeFreezeFrozen(h, h.last);
	while (h.last < tic)
		freeze_Push(h, (h.last + 1 == tic) ? bFrozen : bWas);
}

unsigned int ComputeFreezeMask(const SnapFreezeHist& h, int tic)
{
	unsigned int mask = 0;
	for (int k = 0; k < SNAP_FREEZE_BITS; ++k)
		mask |= ComputeFreezeFrozen(h, tic - k) ? (1u << k) : 0u;
	return mask;
}

void ComputeFreezeTake(SnapFreezeHist& h, int tic, unsigned int mask)
{
	const int oldest = tic - (SNAP_FREEZE_BITS - 1);
	if (freeze_Apart(h, tic))
		freeze_Start(h, oldest);
	// [Kaori-Chani] Tics between the last one told and this record's bits, as that one was.
	if (h.last < oldest - 1)
		ComputeFreezeNote(h, oldest - 1, ComputeFreezeFrozen(h, h.last));
	int at = (oldest > h.first) ? oldest : h.first;
	const int end = h.last;
	int was = h.count[freeze_Slot(at - 1)], run = was;
	for (; at <= end; ++at)
	{
		const int held = h.count[freeze_Slot(at)];
		const bool bFrozen = (at <= tic) ? (((mask >> (tic - at)) & 1u) != 0) : (held != was);
		was = held;
		run += bFrozen ? 1 : 0;
		h.count[freeze_Slot(at)] = run;
	}
	while (h.last < tic)
		freeze_Push(h, ((mask >> (tic - (h.last + 1))) & 1u) != 0);
}

bool ComputeFreezeSends(const SnapFreezeHist& h, int toldTic, bool bToldFrozen, int now)
{
	const int frozen = ComputeFreezeCount(h, toldTic, now);
	return frozen != ((bToldFrozen && (now > toldTic)) ? now - toldTic : 0);
}

int ComputeFreezeOwed(const SnapFreezeHist& told, const SnapFreezeHist& walked, int from, int to)
{
	return ComputeFreezeCount(told, from, to) - ComputeFreezeCount(walked, from, to);
}

bool ComputeFreezeWalk(const SnapFreezeHist& told, const SnapFreezeHist& walked, int tic,
	SnapFreezeDebt& debt)
{
	const bool bTold = ComputeFreezeFrozen(told, tic);
	const int last = tic - 1, back = last - SNAP_FREEZE_OWED;
	if (walked.bHave == false)
	{
		debt.from = last;
		debt.owed = 0;
		return bTold;
	}
	if (debt.from < back)
	{
		debt.owed += ComputeFreezeOwed(told, walked, debt.from, back);
		debt.from = back;
		// [Kaori-Chani] The fewest too many at any tic since is what stayed unpaid throughout.
		int unpaid = debt.owed;
		for (int at = back + 1; (at <= last) && (unpaid < 0); ++at)
		{
			const int owed = debt.owed + ComputeFreezeOwed(told, walked, back, at);
			unpaid = (owed > unpaid) ? owed : unpaid;
		}
		debt.owed -= (unpaid < 0) ? unpaid : 0;
	}
	const int owed = debt.owed + ComputeFreezeOwed(told, walked, debt.from, last);
	return (owed != 0) ? (owed > 0) : bTold;
}

int ComputeFreezeDiffers(const SnapFreezeHist& told, const SnapFreezeHist& walked)
{
	if ((told.bHave == false) || (walked.bHave == false))
		return walked.last;
	int from = (walked.first > told.first) ? walked.first - 1 : told.first - 1;
	if (from < walked.last - SNAP_FREEZE_OWED)
		from = walked.last - SNAP_FREEZE_OWED;
	while ((from < walked.last)
		&& (ComputeFreezeFrozen(told, from + 1) == ComputeFreezeFrozen(walked, from + 1)))
		++from;
	return (from < walked.last) ? from : walked.last;
}

int ComputeFreezeMended(int tics, int owed)
{
	if (tics <= 0)
		return tics;
	return (tics + owed > 0) ? tics + owed : 1;
}

void ComputeFreezeRetake(SnapFreezeHist& walked, const SnapFreezeHist& told, int from)
{
	const int end = walked.last;
	for (walked.last = from; walked.last < end;)
		freeze_Push(walked, ComputeFreezeFrozen(told, walked.last + 1));
}

bool ComputeFreezeStep(const SnapFreezeHist& walked, const SnapFreezeHist& told, int tic)
{
	const bool bWalked = walked.bHave && (tic >= walked.first) && (tic <= walked.last);
	return ComputeFreezeFrozen(bWalked ? walked : told, tic);
}

int ComputeFreezeLeaves(const SnapFreezeHist& h, int floorTic, int leaves, int clock)
{
	if (leaves < 0)
		return leaves;
	// [Kaori-Chani] Each round's later end takes in more frozen tics, none past the clock's.
	int end = leaves;
	for (;;)
	{
		const int next = leaves + ComputeFreezeCount(h, floorTic, (end < clock) ? end : clock);
		if (next == end)
			return end;
		end = next;
	}
}

unsigned int ComputeFreezeAgeMS(const SnapFreezeHist& h, int firstTic, unsigned int ageMS,
	int ticRate)
{
	const double tics = (double)ageMS * (double)ticRate / 1000.0;
	const int whole = (int)tics;
	double frozen = (double)ComputeFreezeCount(h, firstTic - 1, firstTic - 1 + whole);
	if (ComputeFreezeFrozen(h, firstTic + whole))
		frozen += tics - (double)whole;
	const unsigned int ms = (unsigned int)(frozen * 1000.0 / (double)ticRate + 0.5);
	return (ms > ageMS) ? ageMS : ms;
}

unsigned int ComputeFreezeThawed(const SnapFreezeHist& h, unsigned int elapsed, int newestTic)
{
	if (elapsed >= (unsigned int)SNAP_FREEZE_TICS)
		return elapsed;
	return elapsed - (unsigned int)ComputeFreezeCount(h, newestTic - (int)elapsed, newestTic);
}

bool ComputeFreezeExempt(bool bNoTimeFreeze, bool bPlayer, bool bHoldsFreezer, bool bSpectating)
{
	return bNoTimeFreeze || (bPlayer && (bHoldsFreezer || bSpectating));
}

}} // namespace zx::netsnapshot
