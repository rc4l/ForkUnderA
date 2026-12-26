// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: stand_compute.cpp
//
// Description: Whether a player's record stands on the client's floor. See
// stand_compute.h.
//
//-----------------------------------------------------------------------------

#include <math.h>

#include "features/net-snapshot/computation/stand_compute.h"

namespace zx { namespace netsnapshot {

// [Kaori-Chani] In raw 16.16 units: the most a record's height is rounded by, a hair over it, and
// the drop a tic at which PIT_FloorDrop lets go of what stood there.
static const double kHalf = 32768.0;
static const double kHair = 1024.0;
static const double kDrop = 9.0 * 65536.0;

void ComputeStandReset(SnapStand& s)
{
	s = SnapStand();
}

fixed_t ComputeStandTurn(fixed_t z, fixed_t hang)
{
	return (hang != 0) ? -(z + hang) : z;
}

// [Kaori-Chani] The most a stander's record is off their floor.
static double stand_Rounds(double loose)
{
	return kHalf * (1.0 + loose) + kHair;
}

fixed_t ComputeStandCarry(SnapStand& s, int tic, fixed_t floorZ)
{
	const int tics = tic - s.tic;
	if ((s.bHave == false) || (tics <= 0))
		return 0;
	const fixed_t moved = floorZ - s.floorZ;
	// [Kaori-Chani] A client that ran several tics since shares the rise between them.
	const double each = (double)moved / (double)tics;
	const bool bDrops = (each <= -kDrop);
	for (int n = (tics < SNAP_STAND_BACK) ? tics : SNAP_STAND_BACK; n > 0; --n)
	{
		for (int k = SNAP_STAND_BACK - 1; k > 0; --k)
			s.rise[k] = s.rise[k - 1];
		s.rise[0] = bDrops ? (fixed_t)0 : (fixed_t)each;
	}
	s.tic = tic;
	s.floorZ = floorZ;
	if (bDrops)
	{
		// [Kaori-Chani] Where it was says nothing now, as the server's player falls from there.
		for (int k = 0; k < SNAP_STAND_BACK; ++k)
			s.rise[k] = 0;
		s.bStands = false;
	}
	if (s.bStands == false)
		return 0;
	s.z = s.z + moved;
	return (s.hang != 0) ? -moved : moved;
}

bool ComputeStandKnown(const SnapStand& s, const fixed_t at[3], int serverTic)
{
	return s.bHave && (s.serverTic == serverTic) && (s.at[0] == at[0]) && (s.at[1] == at[1])
		&& (s.at[2] == at[2]);
}

void ComputeStandLevel(SnapStand& s, bool bLevel)
{
	s.level = bLevel ? s.level + 1 : 0;
}

bool ComputeStandsOn(const SnapStand& s, fixed_t z, fixed_t floorZ, double loose)
{
	if (s.level == 0)
		return false;
	const double off = (double)z - (double)floorZ;
	const double rounds = stand_Rounds(loose);
	double low = 0.0, high = 0.0;
	// [Kaori-Chani] A jump's top is level for one record, so a moving floor's reach takes two.
	if (s.level > 1)
	{
		double was = 0.0;
		for (int k = 0; k < SNAP_STAND_BACK; ++k)
		{
			was -= (double)s.rise[k];
			low = (was < low) ? was : low;
			high = (was > high) ? was : high;
		}
		const double ahead = (double)s.rise[0] * (double)SNAP_STAND_AHEAD;
		low = (ahead < low) ? ahead : low;
		high = (ahead > high) ? ahead : high;
	}
	return (off >= low - rounds) && (off <= high + rounds);
}

bool ComputeStandsOnTop(const SnapStand& s, fixed_t z, fixed_t floorZ, fixed_t top)
{
	const double rise = (double)s.rise[0];
	const double within = 2.0 * kHalf + (double)SNAP_STAND_AHEAD * ((rise < 0.0) ? -rise : rise);
	const double off = (double)top - (double)z;
	return ((double)top > (double)floorZ + kHair) && (off >= -within) && (off <= within);
}

fixed_t ComputeStandTake(SnapStand& s, const fixed_t at[3], int serverTic, int tic, bool bStands,
	bool bOnThing, fixed_t floorZ, fixed_t inset)
{
	const double off = (double)s.z - (double)at[2];
	const bool bNear = (s.level == 0) || ((off >= -(kHalf + kHair)) && (off <= kHalf + kHair));
	const bool bKeeps = s.bHave && (bStands == false) && (bOnThing == false) && bNear
		&& (s.at[2] == at[2]);
	if (bKeeps == false)
		s.z = bStands ? floorZ : at[2];
	for (int a = 0; a < 3; ++a)
		s.at[a] = at[a];
	s.bHave = true;
	s.bStands = bStands;
	s.serverTic = serverTic;
	s.tic = tic;
	s.floorZ = floorZ;
	s.inset = inset;
	return s.z;
}

fixed_t ComputeStandLag(const SnapStand& s, fixed_t frac)
{
	if ((s.bHave == false) || (s.bStands == false))
		return 0;
	const fixed_t lag = (fixed_t)((double)s.rise[0] * (1.0 - (double)frac / 65536.0));
	return (s.hang != 0) ? -lag : lag;
}

fixed_t ComputeStandPast(fixed_t z, fixed_t floorZ, bool bLevel, bool bOnThing, fixed_t wireZ,
	double loose)
{
	const double off = fabs((double)z - (double)wireZ);
	return (bLevel && (bOnThing == false) && (z == floorZ) && (off <= stand_Rounds(loose)))
		? z : wireZ;
}

} } // namespace zx::netsnapshot
