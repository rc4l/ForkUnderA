// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Doruk-Aksoy
//
// Filename: detour_compute.h
//
// Description: A detour: a SetState from outside an actor's own tick into a
// zero-tic chain that runs a mirror's actions, which the actor leaves within
// the tic, so no record shows it. Pure: capture.cpp notes one, clienttrack.cpp
// sends it and ghostactor.cpp runs it on the mirror.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_DETOUR_COMPUTE_H__
#define __SNAP_DETOUR_COMPUTE_H__

// [Doruk-Aksoy] How far a detour's zero-tic chain is walked, SetState's own pathological-loop bound.
#define SNAP_DETOUR_WALK	64

namespace zx { namespace netsnapshot {

// [Doruk-Aksoy] Whether a chain entered at `entry` passes a state `runs` allows before its first timed state, `tics` and `next` reading the chain.
template <typename State, typename Tics, typename Next, typename Runs>
inline bool ComputeDetourRuns(State entry, Tics tics, Next next, Runs runs)
{
	State p = entry;
	for (unsigned int k = 0; (k < SNAP_DETOUR_WALK) && (p != State()); ++k)
	{
		if (tics(p) != 0)
			return false;
		if (runs(p))
			return true;
		p = next(p);
	}
	return false;
}

// [Doruk-Aksoy] Whether a server notes a SetState from outside the actor's own tick as a detour: clients' mirrors run its actions and no legacy command's copy, it is the tic's first, and it enters a zero-tic state.
bool ComputeDetourNoted(bool bMirrorsRun, bool bNotedThisTic, bool bZeroTicEntry);

// [Doruk-Aksoy] Whether a client is sent a noted detour, branched or not, since a branch names only the timed state it landed in: the client holds the entity within the cull.
bool ComputeDetourSends(bool bNoted, bool bPresent, bool bInRange);

// [Doruk-Aksoy] Whether a mirror runs a detour event: not a copy of the last one it ran.
bool ComputeDetourApplies(int evTic, bool bRanOne, int lastRanTic);

// [Doruk-Aksoy] The server tic a detour ran on, a tic before its 16-bit stamp widened against the newest tic, as a snapshot stamped G holds the server's actions through G-1.
int ComputeDetourTic(int newestGameTic, unsigned short stamp);

// [Doruk-Aksoy] The tics the mirrors' clock stands past a step's or a detour's, which what it spawns is owed, capped at maxOwed and never below 0.
unsigned int ComputeStepOwed(int clockTic, int stepTic, unsigned int maxOwed);

}} // namespace zx::netsnapshot

#endif // __SNAP_DETOUR_COMPUTE_H__
