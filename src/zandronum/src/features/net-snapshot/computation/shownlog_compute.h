// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: shownlog_compute.h
//
// Description: The frames that drew one player and where each showed them, kept for
// the bridge's player.shown so a lane can judge what the screen has rather than
// where a mirror ends a tic. Pure: ghostactor.cpp notes each frame's places.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_SHOWNLOG_COMPUTE_H__
#define __SNAP_SHOWNLOG_COMPUTE_H__

#include <vector>

#include "basictypes.h"		// fixed_t

namespace zx { namespace netsnapshot {

// [Kaori-Chani] The frames kept between two takes, some two minutes of them at 35 a second.
static const unsigned int SNAP_SHOWN_FRAMES = 4096;

// [Kaori-Chani] A frame drawn `frac` of the way through client tic `tic`, and where it showed them;
// and, as that tic was played, their newest snapshot's place and the tics of theirs waiting, -1
// for one whose records aren't played.
struct SnapShownFrame
{
	int		tic;
	fixed_t	frac;
	fixed_t	at[3];
	int		waits;
	fixed_t	newest[3];
};

// [Kaori-Chani] A player's newest place and waiting tics as tic `tic` was played, and the last few
// tics', kept apart as a frame may draw one while the game thread plays the next.
struct SnapShownTold
{
	int		tic = -1;
	int		waits = -1;
	fixed_t	at[3];
};
static const int SNAP_SHOWN_TOLDS = 4;
struct SnapShownTolds
{
	SnapShownTold	at[SNAP_SHOWN_TOLDS];
};

// [Kaori-Chani] Whose frames are kept, -1 for nobody's, and how many found no room.
struct SnapShownLog
{
	int							player = -1;
	unsigned int				lost = 0;
	std::vector<SnapShownFrame>	frames;
};

void ComputeShownTold(SnapShownTolds& t, const SnapShownTold& told);

// [Kaori-Chani] Gives a frame what was kept as its tic was played, `waits` -1 where nothing was.
void ComputeShownFill(const SnapShownTolds& t, int playedTic, SnapShownFrame& frame);

// [Kaori-Chani] A frame that drew a player, kept only where it is the one last asked for.
void ComputeShownNote(SnapShownLog& log, int player, const SnapShownFrame& frame);

// [Kaori-Chani] Hands over what was kept of a player since the last take, none for one not kept
// till now, and keeps theirs from here on; returns how many frames found no room.
unsigned int ComputeShownTake(SnapShownLog& log, int player, std::vector<SnapShownFrame>& out);

} } // namespace zx::netsnapshot

#endif // __SNAP_SHOWNLOG_COMPUTE_H__
