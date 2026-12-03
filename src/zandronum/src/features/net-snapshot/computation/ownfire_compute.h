// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: ownfire_compute.h
//
// Description: The own-fire census's pairing: each of the local player's shots, stamped at the
// tic its fire was predicted, with the missile a payload brought once its server had processed
// that tic, whichever of the two the client meets first, timed from when the client predicted
// the tic that payload served.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_OWNFIRE_COMPUTE_H__
#define __SNAP_OWNFIRE_COMPUTE_H__

namespace zx { namespace netsnapshot {

// [Kaori-Chani] Shots and missiles held for pairing each, the oldest given up first.
#define SNAP_OWNFIRE_RING	8
// [Kaori-Chani] Predicted tics whose local time is held, for a missile up to 3.6 s behind its tic.
#define SNAP_OWNFIRE_TICS	128

// [Kaori-Chani] A shot: the tic its fire was predicted, when, and where the player stood.
struct SnapOwnShot
{
	unsigned int	tic;
	unsigned int	ms;
	int				x, y;
};

// [Kaori-Chani] A missile entering near the player: the client tic its payload's server had
// processed, its arrival, its position and its id.
struct SnapOwnMissile
{
	unsigned int	servedTic;
	unsigned int	ms;
	int				x, y;
	unsigned int	id;
};

// [Kaori-Chani] What is held, each predicted tic's local time among it, and the rules: the match
// radius in map units and the window in ms.
struct SnapOwnFire
{
	SnapOwnShot		shots[SNAP_OWNFIRE_RING];
	unsigned int	nShots;
	SnapOwnMissile	missiles[SNAP_OWNFIRE_RING];
	unsigned int	nMissiles;
	int				radius;
	unsigned int	windowMS;
	unsigned int	ticNum[SNAP_OWNFIRE_TICS];
	unsigned int	ticMS[SNAP_OWNFIRE_TICS];
	bool			ticHeld[SNAP_OWNFIRE_TICS];
	unsigned int	newestTic;
	bool			haveTic;
};

// [Kaori-Chani] A pairing's outcome: whether paired, the wait from its served tic's predicted time
// (0 if met first), fire to served tics, whether that time was held, the id, and shots given up.
struct SnapOwnFireOut
{
	bool			paired;
	unsigned int	waitMS;
	unsigned int	windupTics;
	bool			timed;
	unsigned int	id;
	unsigned int	expired;
};

void ComputeOwnFireReset(SnapOwnFire& f, int radius, unsigned int windowMS);

// [Kaori-Chani] Holds the local time the client predicted `tic` at, where a pair's wait starts.
void ComputeOwnFireTic(SnapOwnFire& f, unsigned int tic, unsigned int ms);

// [Kaori-Chani] Whether a missile serves a shot: its server had processed the shot's tic, it
// entered within the radius, and the two fall within the window of each other either way.
bool ComputeOwnFireServes(const SnapOwnFire& f, const SnapOwnShot& s, const SnapOwnMissile& m);

// [Kaori-Chani] Arms a shot, pairing it with the oldest held missile that serves it; false for a
// second arm at a tic already held, which is the same shot, not another.
bool ComputeOwnFireArm(SnapOwnFire& f, const SnapOwnShot& s, SnapOwnFireOut& out);

// [Kaori-Chani] Notes a missile, pairing it with the newest held shot it serves, or holding it
// for the shot whose arm comes after it, as on a LAN where the missile lands first.
void ComputeOwnFireMissile(SnapOwnFire& f, const SnapOwnMissile& m, SnapOwnFireOut& out);

}} // namespace zx::netsnapshot

#endif // __SNAP_OWNFIRE_COMPUTE_H__
