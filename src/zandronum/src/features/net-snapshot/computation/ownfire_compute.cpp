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
	for (unsigned int i = 0; i < SNAP_OWNFIRE_TICS; ++i)
		f.ticHeld[i] = false;
	f.newestTic = 0;
	f.haveTic = false;
}

void ComputeOwnFireTic(SnapOwnFire& f, unsigned int tic, unsigned int ms)
{
	const unsigned int slot = tic % SNAP_OWNFIRE_TICS;
	f.ticNum[slot] = tic;
	f.ticMS[slot] = ms;
	f.ticHeld[slot] = true;
	if ((f.haveTic == false) || ((int)(tic - f.newestTic) > 0))
		f.newestTic = tic;
	f.haveTic = true;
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

// [Kaori-Chani] Timed from the client's prediction of the missile's served tic, 0 if met before it,
// and untimed once that tic's time has left the ring or when none was ever held.
static void ownfire_Pair(const SnapOwnFire& f, const SnapOwnShot& s, const SnapOwnMissile& m,
	SnapOwnFireOut& out)
{
	out.paired = true;
	out.id = m.id;
	out.windupTics = m.servedTic - s.tic;
	out.waitMS = 0;
	out.timed = f.haveTic;
	if ((f.haveTic == false) || ((int)(m.servedTic - f.newestTic) > 0))
		return;
	const unsigned int slot = m.servedTic % SNAP_OWNFIRE_TICS;
	if ((f.ticHeld[slot] == false) || (f.ticNum[slot] != m.servedTic))
	{
		out.timed = false;
		return;
	}
	const int waited = (int)(m.ms - f.ticMS[slot]);
	out.waitMS = (waited > 0) ? (unsigned int)waited : 0;
}

bool ComputeOwnFireArm(SnapOwnFire& f, const SnapOwnShot& s, SnapOwnFireOut& out)
{
	out.paired = false;
	out.waitMS = 0;
	out.windupTics = 0;
	out.timed = false;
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
			ownfire_Pair(f, s, f.missiles[i], out);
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
	out.windupTics = 0;
	out.timed = false;
	out.id = 0;
	out.expired = 0;
	ownfire_Expire(f, m.ms, out);
	for (unsigned int i = f.nShots; i-- > 0; )
	{
		if (ComputeOwnFireServes(f, f.shots[i], m))
		{
			ownfire_Pair(f, f.shots[i], m, out);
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
