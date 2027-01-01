// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida
//
// Description: An actor's end. See ended_compute.h.
//

#include <math.h>

#include <algorithm>

#include "features/net-snapshot/computation/ended_compute.h"
#include "features/net-snapshot/computation/ack_compute.h"
#include "features/net-snapshot/computation/interest_compute.h"

bool zx::netsnapshot::ComputeEndRuns(bool bArrives, bool bRanOne, unsigned int ranGen,
	unsigned int gen)
{
	return (bArrives == false) && ((bRanOne == false) || (ranGen != gen));
}

bool zx::netsnapshot::ComputeEndHides(bool bArrives, unsigned int posAheadMS)
{
	return (bArrives == false) && (posAheadMS == 0);
}

bool zx::netsnapshot::ComputeEndKept(bool bCarried, bool bFlown, bool bTells, bool bRuns)
{
	return ((bCarried == false) && bFlown) || (bTells && bRuns);
}

bool zx::netsnapshot::ComputeLastRuns(int overTic, int newestTic, bool bItem)
{
	return overTic <= newestTic + (bItem ? 0 : SNAP_LAST_EARLY);
}

int zx::netsnapshot::ComputeLastOver(const SnapHeard& heard, int overTic, int newestTic,
	int heldTic)
{
	if ((overTic >= newestTic) || (newestTic < heldTic))
		return overTic;
	for (int told = std::max(overTic + 1, newestTic - kSnapHeardTics); told <= newestTic; ++told)
	{
		if ((ComputeHeardWhole(heard, told) == false)
			&& ComputeAckSettled(heard.seq, heard.lag, (unsigned int)(newestTic + 1 - told)))
			return told - 1;
	}
	return newestTic;
}

int zx::netsnapshot::ComputeLastTic(int tic, int newestTic)
{
	return std::min(tic, newestTic);
}

bool zx::netsnapshot::ComputeLastTold(bool bMoved, bool bBranched, bool bNoted, bool bPasses)
{
	return bMoved || ((bNoted == false) && (bBranched || (bPasses == false)));
}

unsigned int zx::netsnapshot::ComputeEndSpan(bool bWay, bool bTold, bool bDied, int wayTic, int now)
{
	if ((bWay == false) || (now <= wayTic))
		return 0u;
	return (unsigned int)(now - wayTic) | (bTold ? SNAP_END_APART : 0u) | (bDied ? SNAP_END_DIED : 0u);
}

int zx::netsnapshot::ComputeSpanTics(unsigned int span)
{
	return (int)(span & ~(SNAP_END_APART | SNAP_END_DIED));
}

int zx::netsnapshot::ComputeLeftAge(int age, int gone)
{
	return (age > gone) ? age - gone : 0;
}

bool zx::netsnapshot::ComputeLastMoved(const fixed_t* was, const fixed_t* vel, const fixed_t* at)
{
	for (int a = 0; a < 3; ++a)
	{
		if (fabs((double)at[a] - (double)was[a] - (double)vel[a]) > SNAPLAST_REACH * 65536.0)
			return true;
	}
	return false;
}

bool zx::netsnapshot::ComputeLastNoted(unsigned int found, bool bBranched)
{
	const unsigned int ends = SNAPLAST_STOPS | SNAPLAST_MAKES;
	return ((found & ends) == ends) && (bBranched || ((found & SNAPLAST_JUMPS) != 0));
}

bool zx::netsnapshot::ComputeWayNoted(unsigned int found, bool bDrawn)
{
	const unsigned int ends = SNAPLAST_JUMPS | SNAPLAST_NEAR;
	return ((found & ends) == ends) && ((bDrawn == false) || ((found & SNAPLAST_BLIND) != 0));
}

bool zx::netsnapshot::ComputeWayKept(int notedTic, int now, bool bDoubt)
{
	const int since = now - notedTic;
	return (since >= 0) && (since <= (bDoubt ? SNAP_WAY_MOST : SNAP_WAY_LEAST));
}

bool zx::netsnapshot::ComputeEndDrops(unsigned int captures, unsigned int told)
{
	return (told > SNAP_END_LINGER) || (captures >= SNAP_END_HOLD);
}

bool zx::netsnapshot::ComputeEndCopies(unsigned int captures)
{
	unsigned int copies, spacing, deadline;
	ComputeEventDelivery(true, copies, spacing, deadline);
	const unsigned int since = captures - 1;
	return (since > 0) && ((since % spacing) == 0) && ((since / spacing) < copies);
}

int zx::netsnapshot::ComputeEndTic(int gameTic, int beganTic, int heldTic)
{
	return std::min(gameTic, std::max(beganTic, heldTic));
}

unsigned char zx::netsnapshot::ComputeEndSpawnAge(int now, int spawnTic, bool bFlown, int most)
{
	const int age = now - spawnTic;
	if (age <= 0)
		return 0;
	if (age <= most)
		return (unsigned char)age;
	return bFlown ? (unsigned char)most : (unsigned char)0;
}

bool zx::netsnapshot::ComputeWayRuns(bool bSeed, bool bRanOne, int ranTic, int tic)
{
	return (bSeed == false) && ((bRanOne == false) || (tic > ranTic));
}

void zx::netsnapshot::ComputeTurnsStart(SnapEndTurns& t)
{
	t.value = 0;
	t.place = 1;
	t.bTold = false;
}

bool zx::netsnapshot::ComputeTurnsAdd(SnapEndTurns& t, unsigned int taken, unsigned int named)
{
	t.bTold = true;
	if ((taken > 0) && ((t.place == 0) || (taken > (SNAP_END_TURNS_MOST - t.value) / t.place)))
		return false;
	t.value += taken * t.place;
	t.place = (t.place > SNAP_END_TURNS_MOST / (named + 1)) ? 0 : t.place * (named + 1);
	return true;
}

unsigned int zx::netsnapshot::ComputeTurnsTake(unsigned int& value, unsigned int named)
{
	const unsigned int taken = value % (named + 1);
	value /= named + 1;
	return taken;
}
