// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

#include "entryage_compute.h"

namespace zx { namespace netsnapshot {

void ComputeEntryStep(SnapEntryTrack& t, bool bNewState, int tics, int now)
{
	if (bNewState || (tics > t.lastTics))
	{
		t.entryTic = now;
		t.stay = tics;
	}
	t.lastTics = tics;
}

int ComputeEntryAge(const SnapEntryTrack& t, int tics, int now)
{
	int age = (now > t.entryTic) ? now - t.entryTic : 0;
	// [Kaori-Chani] A stay counts down a tic a tic, so what it has run is its age where shorter.
	if ((t.stay >= 0) && (tics >= 0) && (tics <= t.stay) && (t.stay - tics < age))
		age = t.stay - tics;
	return age;
}

int ComputeNotedAge(int notedTic, int now)
{
	const int age = now - 1 - notedTic;
	return (age > 0) ? age : 0;
}

int ComputeStampedAge(bool bNoted, int notedTic, const SnapEntryTrack& t, int tics, int now)
{
	return bNoted ? ComputeNotedAge(notedTic, now) : ComputeEntryAge(t, tics, now);
}

bool ComputeNotedSince(bool bNoted, int notedTic, int lastTic)
{
	return bNoted && (notedTic >= lastTic);
}

int ComputeEnterSpawnTic(int enterTic, int spawnAge, int appearAge, int horizon)
{
	return enterTic - (((spawnAge == 0) && (appearAge > 0)) ? horizon + 1 : spawnAge);
}

int ComputeNotedSpawnTic(bool bNoted, int notedTic, int now)
{
	return bNoted ? notedTic : now;
}

bool ComputeTellsHead(bool bDying, int headTic, int spawnTic)
{
	return bDying || (headTic == spawnTic);
}

int ComputeHeadAge(bool bTells, bool bNoted, bool bOnHead, int headTic, int now)
{
	const int age = ComputeNotedAge(headTic, now);
	return (bTells && bNoted && (bOnHead == false) && (age <= SNAP_HEAD_HORIZON)) ? age + 1 : 0;
}

bool ComputeStateToldAgain(bool bSame, int wasEntry, int entry, bool bRests, bool bHeld,
	bool bAgeCapped)
{
	return bSame && (entry - wasEntry > 1) && (bRests == false) && (bHeld == false)
		&& (bAgeCapped == false);
}

}} // namespace zx::netsnapshot
