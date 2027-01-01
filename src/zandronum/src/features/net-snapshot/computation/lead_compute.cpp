// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: lead_compute.cpp
//
// Description: Where a player is guessed to stand a tic on (lead_compute.h).
//
//-----------------------------------------------------------------------------

#include <math.h>

#include "features/net-snapshot/format.h"
#include "features/net-snapshot/computation/lead_compute.h"

namespace zx { namespace netsnapshot {

static bool lead_Same(const fixed_t a[3], const fixed_t b[3])
{
	return (a[0] == b[0]) && (a[1] == b[1]) && (a[2] == b[2]);
}

// [Kaori-Chani] A record's vertical speed away from the ground, which one who hangs has over them.
static fixed_t lead_Rise(const SnapLeadTold& told)
{
	return (told.hang != 0) ? -told.vel[2] : told.vel[2];
}

void ComputeLeadReset(SnapLeadStill& s)
{
	s = SnapLeadStill();
}

bool ComputeLeadRests(SnapLeadStill& s, const SnapLeadTold& told)
{
	if ((s.count > 0) && (told.tic < s.now.tic))
		ComputeLeadReset(s);
	if ((s.count == 0) || (told.tic != s.now.tic))
	{
		s.was = s.now;
		s.count = (s.count < 2) ? s.count + 1 : 2;
	}
	const bool bStill = (s.count > 1) && lead_Same(s.was.at, told.at);
	s.now.tic = told.tic;
	s.now.still = bStill ? s.was.still + (told.tic - s.was.tic) : 0;
	for (int a = 0; a < 3; ++a)
		s.now.at[a] = told.at[a];
	const bool bSpeed = (told.vel[0] != 0) || (told.vel[1] != 0) || (told.vel[2] != 0);
	return (bSpeed == false) || (s.now.still >= SNAP_LEAD_STILL);
}

SnapLeadPlace ComputeLeadStays(const SnapLeadTold& told)
{
	SnapLeadPlace out = SnapLeadPlace();
	out.tic = told.tic;
	out.hang = told.hang;
	out.at[0] = told.at[0];
	out.at[1] = told.at[1];
	out.at[2] = told.z;
	for (int a = 0; a < 3; ++a)
		out.ahead[a] = out.at[a];
	return out;
}

SnapLeadPlace ComputeLeadFree(const SnapLeadTold& told)
{
	SnapLeadPlace out = ComputeLeadStays(told);
	const fixed_t way[3] = { told.vel[0], told.vel[1], lead_Rise(told) };
	for (int a = 0; a < 3; ++a)
		out.at[a] = out.ahead[a] = out.at[a] + way[a];
	out.bMoved = true;
	return out;
}

bool ComputeLeadGoesOn(const SnapLeadStill& s, const SnapLeadTold& told)
{
	return ((told.misc & SNAPMISC_CORPSE) == 0) && (s.now.still == 0);
}

double ComputeLeadShare(unsigned int landsMS, unsigned int endMS, int ticRate)
{
	const double share = (double)(int)(endMS - landsMS) * (double)ticRate / 1000.0;
	return (share < 0.0) ? 0.0 : ((share > 1.0) ? 1.0 : share);
}

fixed_t ComputeLeadHeight(fixed_t full, WORD misc)
{
	if (misc & SNAPMISC_CORPSE)
		return full / 4;
	const double factor = (double)CrouchFromWire(
		(WORD)((misc & SNAPMISC_CROUCH_MASK) >> SNAPMISC_CROUCH_SHIFT), 65536) / 65536.0;
	return (fixed_t)((double)full * factor);
}

double ComputeLeadLoose(fixed_t hang, WORD misc)
{
	const int step = (int)((misc & SNAPMISC_CROUCH_MASK) >> SNAPMISC_CROUCH_SHIFT);
	if ((step == 0) || (misc & SNAPMISC_CORPSE))
		return 0.0;
	// [Kaori-Chani] The 15 steps go down to half, so `hang` is 30 less `step` of a full one's 30.
	return ((double)hang / (double)(60 - 2 * step)) / 32768.0;
}

int ComputeLeadSteps(const fixed_t vel[3])
{
	const double x = fabs((double)vel[0]), y = fabs((double)vel[1]);
	const double units = ceil(((x > y) ? x : y) / 65536.0);
	return (units > (double)SNAP_LEAD_STEPS) ? SNAP_LEAD_STEPS : (int)units;
}

fixed_t ComputeLeadAlong(fixed_t from, fixed_t vel, int done, int steps)
{
	return from + ((done == steps) ? vel
		: (fixed_t)((double)vel * (double)done / (double)steps));
}

bool ComputeLeadPasses(fixed_t top, fixed_t bottom, fixed_t height, fixed_t maxStep,
	bool bReversed, fixed_t& z)
{
	if (top - bottom < height)
		return false;
	if (bReversed)
	{
		if ((z + height - top > maxStep) || (bottom > z))
			return false;
		z = (z + height > top) ? top - height : z;
		return true;
	}
	if ((bottom - z > maxStep) || (top - z < height))
		return false;
	z = (bottom > z) ? bottom : z;
	return true;
}

bool ComputeLeadOnSlope(const SnapLeadTold& told, fixed_t planeZ, double tilt)
{
	return (tilt > 0.0) && (told.vel[2] == 0)
		&& (fabs((double)planeZ - (double)told.z) <= (1.0 + tilt) * 65536.0);
}

void ComputeLeadLands(const SnapLeadTold& told, fixed_t z, const SnapLeadGround& ground,
	SnapLeadPlace& out)
{
	const fixed_t rise = lead_Rise(told);
	z = ground.bSlope ? ground.floorZ : z + rise;
	if (z + ground.height > ground.ceilingZ)
		z = ground.ceilingZ - ground.height;
	if (z < ground.floorZ)
		z = ground.floorZ;
	out.at[2] = z;
	out.bStands = (rise <= 0) && (z == ground.floorZ);
}

} } // namespace zx::netsnapshot
