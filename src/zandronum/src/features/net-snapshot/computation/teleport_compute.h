// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: teleport_compute.h
//
// Description: A move the server makes in a tic, which a client draws as a
// jump rather than smoothing across: which moves are sent as SNAPEV_TELEPORT,
// whether a ghost's newest position is past its teleport, and whether a pair
// of positions straddles it. Pure: capture.cpp notes the moves, and
// sample_compute and smooth_compute read the tic.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_TELEPORT_COMPUTE_H__
#define __SNAP_TELEPORT_COMPUTE_H__

// [Kaori-Chani] The tics within which a script's next move of the same actor continues a series,
// drawn as motion, as an A_Warp follower or a SetActorPosition loop moves every tic or two.
#define SNAP_TELEPORT_SERIES_TICS	4

namespace zx { namespace netsnapshot {

// [Kaori-Chani] Whether a move on `tic` goes out as a teleport: P_Teleport's always, a script's
// unless the same actor was moved by one within SNAP_TELEPORT_SERIES_TICS before it.
bool ComputeTeleportSends(bool bScripted, bool bMovedBefore, int lastMoveTic, int tic);

// [Kaori-Chani] Whether a teleport goes to a client viewing from `units` away: within the cull, and
// a player's from any distance, as it alone lands them.
bool ComputeTeleportGoesTo(bool bPlayer, double units, int cullUnits);

// [Kaori-Chani] Whether a position recorded on `posTic` stands at or past the teleport told.
bool ComputeTeleportReached(bool bHave, int teleportTic, int posTic);

// [Kaori-Chani] Whether the teleport lies between two positions, the older before it and the newer
// at or past it, which a pose must not be drawn between.
bool ComputeTeleportSplits(bool bHave, int teleportTic, int oldPosTic, int newPosTic);

}} // namespace zx::netsnapshot

#endif
