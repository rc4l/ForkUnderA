// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: watchplay_compute.h
//
// Description: The records of the player a client watches, held as they come
// and played one a tic, by the rule legacy plays its move commands by, so a
// jittered link shows them evenly. Pure: ghostactor.cpp notes the records and
// puts the player where the played one says.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_WATCHPLAY_COMPUTE_H__
#define __SNAP_WATCHPLAY_COMPUTE_H__

#include "basictypes.h"		// fixed_t
#include "tables.h"			// angle_t

namespace zx { namespace netsnapshot {

// [Kaori-Chani] The server tics held: a player further behind than that goes on to the oldest.
static const int SNAP_WATCH_TICS = 16;

// [Kaori-Chani] What UpdatePlayerExtraData tells of a watched player's view, as it carries it.
struct SnapWatchView
{
	int		pitch, viewZ, bob, roll;
	int		waterLevel;
	int		buttons;
};

// [Kaori-Chani] A watched player as one server tic left them.
struct SnapWatchRecord
{
	int				tic;
	fixed_t			at[3];
	fixed_t			vel[3];
	angle_t			angle;
	WORD			misc;
	int				recordTic;		// of the record they were last told by
	bool			bLanded;		// a teleport brought them here
	bool			bView;			// whether `view` was told with this tic
	SnapWatchView	view;
};

// [Kaori-Chani] The watched player's records by tic, and the tic they are played at.
struct SnapWatch
{
	int				player;			// -1 for none
	bool			bHave;			// a record has come, so the tics below hold
	int				newest;			// the newest record's tic
	int				played;
	int				came;			// `newest` as the last play found it
	unsigned int	steady;			// plays in a row that each found a new one
	bool			bLands;			// the last play took them somewhere at once
	bool			bMoved;			// a command moved them ahead of the record that tells it
	int				movedAt;		// `newest` then
	SnapWatchRecord	at[SNAP_WATCH_TICS];
};

void ComputeWatchReset(SnapWatch& w, int player);

// [Kaori-Chani] Takes a tic's record, the first being played at once; one for a tic held already
// is its later half, which keeps the landing and the view the first told.
void ComputeWatchNote(SnapWatch& w, const SnapWatchRecord& r);

// [Kaori-Chani] One client tic: a tic on where one waits, and a second where more than one is
// left, or one is and they have come steadily for a second, but at once past a teleport.
void ComputeWatchPlay(SnapWatch& w, int gametic, unsigned int ticRate);

// [Kaori-Chani] Plays all that waits at once, as at a death or while the world is frozen.
void ComputeWatchClear(SnapWatch& w);

// [Kaori-Chani] A command moved them: they stay there till a record newer than any held comes.
void ComputeWatchMoved(SnapWatch& w);

// [Kaori-Chani] The player as played now, between the tics either side where its own was lost;
// false for none, or while a command's move stands.
bool ComputeWatchShown(const SnapWatch& w, SnapWatchRecord& out);

} } // namespace zx::netsnapshot

#endif // __SNAP_WATCHPLAY_COMPUTE_H__
