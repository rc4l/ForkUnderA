// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: watchplay_compute.h
//
// Description: The records of the remote players a client plays, held as they
// come and played one a tic, by the rule legacy plays its move commands by, all
// on one tic they share, so a jittered link shows them evenly, and run on from
// by a tic where the next is late. Pure: ghostactor.cpp notes the records and
// puts each player where theirs say.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_WATCHPLAY_COMPUTE_H__
#define __SNAP_WATCHPLAY_COMPUTE_H__

#include "basictypes.h"		// fixed_t
#include "tables.h"			// angle_t
#include "features/net-snapshot/computation/drawntic_compute.h"	// SnapAhead

namespace zx { namespace netsnapshot {

// [Kaori-Chani] The server tics of records held for each player.
static const int SNAP_WATCH_TICS = 16;

// [Kaori-Chani] The most tics the played one is left behind the newest: a frame draws from up to
// two before it and the next command answers one after, all within SNAP_DRAWN_BACK.
static const int SNAP_PLAY_BACK = 5;

// [Kaori-Chani] A whole tic drawn ahead of the played one's place, in the halves it is counted in.
static const int SNAP_PLAY_AHEAD = 2;

// [Kaori-Chani] What UpdatePlayerExtraData tells of a watched player's view, as it carries it.
struct SnapWatchView
{
	int		pitch, viewZ, bob, roll;
	int		waterLevel;
	int		buttons;
};

// [Kaori-Chani] A player as one server tic left them, each height turned over (ComputeStandTurn)
// for one who hangs, `hang` tall.
struct SnapWatchRecord
{
	int				tic;
	fixed_t			hang;
	fixed_t			told[3];		// at this client's floor's height for one who stood on it
	fixed_t			at[3];			// where they are drawn, a tic on from it (lead_compute.h)
	bool			bStands;		// there on this client's floor, which `at` is taken from again
	fixed_t			inset;			// what the box that found it was less in radius
	fixed_t			ahead[3];		// and two tics on, where they are drawn while the next is late
	bool			bAheadStands;
	fixed_t			vel[3];
	angle_t			angle, pitch;
	WORD			misc;
	SWORD			floorclip;
	bool			bLanded;		// a teleport brought them here
	bool			bView;			// whether `view` was told with this tic
	SnapWatchView	view;
};

// [Kaori-Chani] The server tic every player's records are played at, and what the rule goes by.
struct SnapPlay
{
	bool			bHave;			// a snapshot has come, so the tics below hold
	int				newest;			// the newest snapshot's tic
	int				played;
	int				lead;			// halves of a tic drawn ahead of its place, 0 with none late
	bool			bPlayed;		// a play has been made since the first came
	int				came;			// `newest` as the last play found it
	unsigned int	steady;			// plays in a row that each found a new one
	bool			bSkips;			// the last play went on past tics nobody is shown at
	SnapAhead		ahead;			// the tics drawn before their own record came
};

// [Kaori-Chani] One player's records by tic, and the tic they are shown at.
struct SnapWatch
{
	bool			bHave;
	int				newest;
	int				from;			// the earliest shown: their first, or where they last landed
	int				shown;			// the played tic, or `from` till that gets there
	int				lead;			// the play's, for one shown at its tic
	bool			bLate;			// the shown tic's place was drawn ahead, and stays as it was
	bool			bLands;			// the last play took them somewhere at once
	bool			bMoved;			// a command moved them ahead of the record that tells it
	int				movedAt;		// `newest` then
	SnapWatchRecord	at[SNAP_WATCH_TICS];
};

// [Kaori-Chani] A snapshot's tic, the first being played at once.
void ComputePlayNote(SnapPlay& p, int tic);

// [Kaori-Chani] The tic to play next and how far ahead to draw, which is all a rule for it decides.
struct SnapPlayStep
{
	int	played;
	int	lead;
};
// [Kaori-Chani] One where one waits, two where more are left or have come steadily for a second;
// with none it draws a tic ahead, given back over two if the late one comes alone.
SnapPlayStep ComputePlayNext(const SnapPlay& p, unsigned int ticRate);

// [Kaori-Chani] One client tic, which leaves nobody more than SNAP_PLAY_BACK behind.
void ComputePlayTic(SnapPlay& p, int gametic, unsigned int ticRate);

// [Kaori-Chani] The tic a play shows everyone on, as a server's history counts them: a tic on from
// the played one's, and what the play drew ahead.
double ComputePlayShown(const SnapPlay& p);

// [Kaori-Chani] Those of the last plays, by the client tic each was made on.
static const int SNAP_PLAYS_KEPT = 8;
struct SnapPlayShown
{
	bool	bHave[SNAP_PLAYS_KEPT];
	int		tic[SNAP_PLAYS_KEPT];
	double	shown[SNAP_PLAYS_KEPT];
};
void ComputePlayShownNote(SnapPlayShown& s, int gametic, double shown);

// [Kaori-Chani] The tic a frame showed them on, `frac` through a copy made as client tic `tic` was
// to start, between the two plays before it; `none` where either isn't kept.
double ComputePlayShownAt(const SnapPlayShown& s, int tic, fixed_t frac, double none);

void ComputeWatchReset(SnapWatch& w);

// [Kaori-Chani] Takes a player's record of a snapshot, `last` the tic of the one before: with none
// from that they start again. A tic's later half keeps the landing and the view the first told.
void ComputeWatchNote(SnapWatch& w, const SnapWatchRecord& r, int last);

// [Kaori-Chani] After each play, the tic a player is shown at: never one before they landed.
void ComputeWatchStep(SnapWatch& w, const SnapPlay& p);

// [Kaori-Chani] A command moved them: they stay there till a record newer than any held comes.
void ComputeWatchMoved(SnapWatch& w);

// [Kaori-Chani] The player as shown now, between the tics either side where its own was lost, and
// ahead of it as far as the play is; false for none, or while a command's move stands.
bool ComputeWatchShown(const SnapWatch& w, SnapWatchRecord& out);

// [Kaori-Chani] The player's newest record, shown yet or not; false for none.
bool ComputeWatchNewest(const SnapWatch& w, SnapWatchRecord& out);

// [Kaori-Chani] The height to draw them at, `floorZ` this client's floor under them now, which
// carries one who stands unless it dropped too fast to in the `tics` since their record.
fixed_t ComputeWatchHeight(const SnapWatchRecord& r, fixed_t floorZ, int tics);

} } // namespace zx::netsnapshot

#endif // __SNAP_WATCHPLAY_COMPUTE_H__
