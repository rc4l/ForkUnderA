// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: shot_compute.h
//
// Description: Which puff the shooter's client predicted a puff the server
// sends it doubles, for the [snap] shots line: the two a pair when they are of
// one class, close in place and the server's no older than a window after.
// Pure: ghostactor.cpp keeps the predicted puffs and asks this as each arrives.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_SHOT_COMPUTE_H__
#define __SNAP_SHOT_COMPUTE_H__

namespace zx { namespace netsnapshot {

// [Kaori-Chani] The predicted puffs kept, and how far a server puff may land from one, in tics
// after it, map units across and map units up or down, and still double it.
constexpr unsigned int kSnapShotPuffs = 32;
constexpr int kSnapShotWindowTics = 70;
constexpr double kSnapShotAcross = 8.0;
constexpr double kSnapShotUpDown = 16.0;

// [Kaori-Chani] A puff the shooter's client predicted on an actor, and whether a server puff has
// already paired with it.
struct SnapShotPuff
{
	unsigned int classId;
	double x, y, z;
	int tic;
	bool onMirror;
	bool paired;
};

// [Kaori-Chani] Whether a server spawn of `classId` on `tic` is a server puff the line counts: its
// class is a kept predicted puff's, which the window still holds, paired or not.
bool ComputeShotPuffCandidate(const SnapShotPuff* puffs, unsigned int count, unsigned int classId,
	int tic);

// [Kaori-Chani] The predicted puff a server puff of `classId` at x, y, z on `tic` doubles: the
// oldest unpaired one of its class within the window, else -1.
int ComputeShotPuffPair(const SnapShotPuff* puffs, unsigned int count, unsigned int classId,
	double x, double y, double z, int tic);

}} // namespace zx::netsnapshot

#endif // __SNAP_SHOT_COMPUTE_H__
