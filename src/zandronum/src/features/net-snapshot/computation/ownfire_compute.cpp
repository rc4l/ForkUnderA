// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

#include "ownfire_compute.h"

namespace zx { namespace netsnapshot {

void ComputeOwnFireReset(SnapOwnFire& f, int radius, unsigned int windowMS)
{
	f.nShots = 0;
	f.nMissiles = 0;
	f.radius = radius;
	f.windowMS = windowMS;
}

bool ComputeOwnFireServes(const SnapOwnFire& f, const SnapOwnShot& s, const SnapOwnMissile& m)
{
	if ((int)(m.servedTic - s.tic) < 0)
		return false;
	const long long dx = (long long)m.x - s.x, dy = (long long)m.y - s.y;
	if ((dx * dx + dy * dy) > (long long)f.radius * f.radius)
		return false;
	const int apart = (int)(m.ms - s.ms);
	return (apart <= (int)f.windowMS) && (apart >= -(int)f.windowMS);
}

// [Kaori-Chani] Gives up what is older than the window at `nowMS`: shots counted unmatched,
// missiles dropped, since one entering near the player need not be the player's.
static void ownfire_Expire(SnapOwnFire& f, unsigned int nowMS, SnapOwnFireOut& out)
{
	unsigned int keep = 0;
	for (unsigned int i = 0; i < f.nShots; ++i)
	{
		if ((int)(nowMS - f.shots[i].ms) > (int)f.windowMS)
			++out.expired;
		else
			f.shots[keep++] = f.shots[i];
	}
	f.nShots = keep;
	keep = 0;
	for (unsigned int i = 0; i < f.nMissiles; ++i)
	{
		if ((int)(nowMS - f.missiles[i].ms) <= (int)f.windowMS)
			f.missiles[keep++] = f.missiles[i];
	}
	f.nMissiles = keep;
}

static void ownfire_Pair(const SnapOwnShot& s, const SnapOwnMissile& m, SnapOwnFireOut& out)
{
	out.paired = true;
	out.waitMS = ((int)(m.ms - s.ms) > 0) ? (m.ms - s.ms) : 0;
	out.id = m.id;
}

bool ComputeOwnFireArm(SnapOwnFire& f, const SnapOwnShot& s, SnapOwnFireOut& out)
{
	out.paired = false;
	out.waitMS = 0;
	out.id = 0;
	out.expired = 0;
	ownfire_Expire(f, s.ms, out);
	for (unsigned int i = 0; i < f.nShots; ++i)
		if (f.shots[i].tic == s.tic)
			return false;
	for (unsigned int i = 0; i < f.nMissiles; ++i)
	{
		if (ComputeOwnFireServes(f, s, f.missiles[i]))
		{
			ownfire_Pair(s, f.missiles[i], out);
			for (unsigned int k = i + 1; k < f.nMissiles; ++k)
				f.missiles[k - 1] = f.missiles[k];
			--f.nMissiles;
			return true;
		}
	}
	if (f.nShots == SNAP_OWNFIRE_RING)
	{
		for (unsigned int k = 1; k < f.nShots; ++k)
			f.shots[k - 1] = f.shots[k];
		--f.nShots;
		++out.expired;
	}
	f.shots[f.nShots++] = s;
	return true;
}

void ComputeOwnFireMissile(SnapOwnFire& f, const SnapOwnMissile& m, SnapOwnFireOut& out)
{
	out.paired = false;
	out.waitMS = 0;
	out.id = 0;
	out.expired = 0;
	ownfire_Expire(f, m.ms, out);
	for (unsigned int i = f.nShots; i-- > 0; )
	{
		if (ComputeOwnFireServes(f, f.shots[i], m))
		{
			ownfire_Pair(f.shots[i], m, out);
			for (unsigned int k = i + 1; k < f.nShots; ++k)
				f.shots[k - 1] = f.shots[k];
			--f.nShots;
			return;
		}
	}
	if (f.nMissiles == SNAP_OWNFIRE_RING)
	{
		for (unsigned int k = 1; k < f.nMissiles; ++k)
			f.missiles[k - 1] = f.missiles[k];
		--f.nMissiles;
	}
	f.missiles[f.nMissiles++] = m;
}

}} // namespace zx::netsnapshot
