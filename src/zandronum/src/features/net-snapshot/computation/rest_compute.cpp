// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida
//
// [Kaori-Chani] A mirror at rest; see the header.

#include "features/net-snapshot/computation/rest_compute.h"

#include <algorithm>
#include <cstdio>

// [Kaori-Chani] An id's bits spread over a word, so near ids fall far apart.
static unsigned int rest_Mix(unsigned int v)
{
	v = (v ^ (v >> 15)) * 2654435761u;
	v = (v ^ (v >> 13)) * 3266489917u;
	return v ^ (v >> 16);
}

bool zx::netsnapshot::ComputeMayRest(const SnapRestVisit& v)
{
	return v.bIdle && !(v.bMoves || v.bOwed || v.bDriven);
}

int zx::netsnapshot::ComputeRestCap(unsigned int id)
{
	return SNAP_REST_LEAST + (int)(rest_Mix(id) % (SNAP_REST_MOST - SNAP_REST_LEAST + 1));
}

int zx::netsnapshot::ComputeRestTics(int stateTics, int cap)
{
	const int tics = (stateTics < 0) ? cap : std::min(stateTics, cap);
	return (tics < 2) ? 0 : tics;
}

zx::netsnapshot::SnapRestStep zx::netsnapshot::ComputeRestStep(int since, int restTics,
	int checkAt)
{
	if ((since < 0) || (since >= restTics))
		return SNAP_REST_OVER;
	return ((checkAt > 0) && (since >= checkAt)) ? SNAP_REST_CHECK : SNAP_REST_ON;
}

int zx::netsnapshot::ComputeRestPaid(int stateTics, int slept)
{
	return (stateTics <= 0) ? stateTics : std::max(stateTics - slept, 1);
}

int zx::netsnapshot::ComputeRestCheckAt(unsigned int id, unsigned int turn, int restTics,
	int share)
{
	if ((share <= 0) || (restTics < 2))
		return 0;
	const unsigned int mix = rest_Mix(id + turn * 65599u);
	if ((mix % (unsigned int)share) != 0)
		return 0;
	return 1 + (int)(rest_Mix(mix) % (unsigned int)(restTics - 1));
}

int zx::netsnapshot::ComputeViewTier(int tier, long long distSq, const SnapTierBands& bands)
{
	if (tier == 0)
		return (distSq > bands.farOut) ? 2 : ((distSq > bands.nearOut) ? 1 : 0);
	if (distSq < bands.nearIn)
		return 0;
	if (tier == 1)
		return (distSq > bands.farOut) ? 2 : 1;
	return (distSq < bands.farIn) ? 1 : 2;
}

bool zx::netsnapshot::ComputeSolidStale(long long movedSq, int dist)
{
	return movedSq * 4 >= (long long)dist * (long long)dist;
}

bool zx::netsnapshot::ComputeMirrorSolid(bool bMay, bool bClass, bool bSolid, long long distSq,
	long long in, long long out)
{
	return bMay && (bSolid ? (distSq <= out) : (bClass && (distSq <= in)));
}

unsigned int zx::netsnapshot::ComputeRestDiffers(const SnapRestPose& a, const SnapRestPose& b)
{
	unsigned int parts = 0;
	for (int k = 0; k < 3; ++k)
	{
		parts |= (a.at[k] != b.at[k]) ? SNAP_REST_PLACE : 0;
		parts |= (a.start[k] != b.start[k]) ? SNAP_REST_START : 0;
		parts |= (a.vel[k] != b.vel[k]) ? SNAP_REST_VEL : 0;
	}
	if ((a.angle != b.angle) || (a.startAngle != b.startAngle) || (a.pitch != b.pitch))
		parts |= SNAP_REST_TURN;
	if ((a.sprite != b.sprite) || (a.frame != b.frame) || (a.alpha != b.alpha)
		|| (a.effects != b.effects))
		parts |= SNAP_REST_LOOK;
	if ((a.flags != b.flags) || (a.renderflags != b.renderflags))
		parts |= SNAP_REST_FLAGS;
	parts |= (a.state != b.state) ? SNAP_REST_STATE : 0;
	parts |= (a.tics != b.tics) ? SNAP_REST_TICS : 0;
	parts |= (a.clock != b.clock) ? SNAP_REST_CLOCK : 0;
	return parts;
}

void zx::netsnapshot::ComputeRestPartsText(unsigned int parts, char * pOut, unsigned int size)
{
	static const char * const s_names[] = { "place", "start", "velocity", "turn", "look", "flags",
		"state", "tics", "clock" };
	pOut[0] = 0;
	unsigned int at = 0;
	for (unsigned int k = 0; k < sizeof(s_names) / sizeof(s_names[0]); ++k)
	{
		if ((parts & (1u << k)) == 0)
			continue;
		const int n = snprintf(pOut + at, size - at, "%s%s", (at > 0) ? " " : "", s_names[k]);
		at = std::min(at + (unsigned int)n, size - 1);
	}
}
