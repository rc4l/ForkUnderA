// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 MGOOOOOO
//
// Filename: viewtold_compute.h
//
// Description: When a client that looks from anywhere but its own living body,
// a spectator or one watching another player, tells the server where, how long
// the server goes by what it was told, and whose eyes it takes for it. Pure:
// apply.cpp asks the first each tic and capture.cpp the others before it culls
// a sound or an effect.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_VIEWTOLD_COMPUTE_H__
#define __SNAP_VIEWTOLD_COMPUTE_H__

namespace zx { namespace netsnapshot {

// [MGOOOOOO] In tics: the least between two tellings, the most between them as one may be lost, and how long the server holds the last.
constexpr int kSnapViewGapTics = 5;
constexpr int kSnapViewResendTics = 70;
constexpr int kSnapViewKeepTics = 175;
// [MGOOOOOO] The move, in units, and the turn that are told once the gap has passed.
constexpr double kSnapViewMove = 64.0;
constexpr unsigned int kSnapViewTurn = 0x20000000;

// [MGOOOOOO] Whether a view is told now: the first at once, one that moved or turned since past the gap, and any at the resend.
bool ComputeViewTold(bool told, int ticsSince, double movedSquared, unsigned int angle,
	unsigned int toldAngle);

// [MGOOOOOO] Whether the server still goes by a view told `ticsSince` tics ago.
bool ComputeViewKept(bool valid, int ticsSince);

// [MGOOOOOO] Whose eyes the server culls by: the client's own camera here, the player it watches, or the place it told.
enum SnapEyes
{
	SNAPEYES_OWN,
	SNAPEYES_WATCHED,
	SNAPEYES_TOLD,
};

// [MGOOOOOO] A place told counts only for one who may look from anywhere, a spectator or a dead player; a living one gets the eyes of the player it watches, where the server lets it, and else its own.
SnapEyes ComputeEyes(bool toldAway, bool spectating, bool dead, bool mayWatch);

}} // namespace zx::netsnapshot

#endif // __SNAP_VIEWTOLD_COMPUTE_H__
