// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: drawntic_compute.h
//
// Description: Which tic a client's screen drew the others on, for the server
// to rewind its shots by: each side's history of where the players stood at
// each snapshot, the tic a drawn place falls on, the one value that suits a
// fill's players best, the byte a move command tells it in, and a byte of
// their own for each player it doesn't suit. Pure: capture.cpp holds the
// server's history, entities.cpp a client's, ghostactor.cpp takes the values
// from each fill, and unlagged.cpp rewinds by them.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_DRAWNTIC_COMPUTE_H__
#define __SNAP_DRAWNTIC_COMPUTE_H__

#include "basictypes.h"		// fixed_t, BYTE

namespace zx { namespace netsnapshot {

// [Kaori-Chani] The tics a history holds, a power of two past the 35 unlagged goes back, and how
// far back of its newest a drawn place is looked for.
static const int SNAP_PAST_TICS = 64;
static const int SNAP_DRAWN_BACK = 8;
// [Kaori-Chani] The steps of a tic the byte tells, and a drawn tic is given in.
static const int SNAP_DRAWN_STEPS = 16;
// [Kaori-Chani] The most steps back the byte tells, its 0 telling nothing.
static const int SNAP_DRAWN_MOST = 254;
// [Kaori-Chani] How far past the tic a command answers those steps are counted from, as a player
// may be drawn up to a tic on from the newest snapshot.
static const int SNAP_DRAWN_AHEAD = SNAP_DRAWN_STEPS;

// [Kaori-Chani] Where a player stood at a snapshot, as the wire rounds it, and whether a teleport
// brought them there.
struct SnapPastPlace
{
	fixed_t	x, y, z;
	fixed_t	height;
	bool	bLanded;
};

// [Kaori-Chani] A player's places by snapshot tic, a slot another tic holds reading as none.
struct SnapPast
{
	bool			bHave;
	int				newest;
	int				tic[SNAP_PAST_TICS];
	SnapPastPlace	at[SNAP_PAST_TICS];
};

void ComputePastReset(SnapPast& p);

// [Kaori-Chani] The place at `tic`, over one noted for it before, whose landing stands; one older
// than the newest is left out, as the place would be a later tic's.
void ComputePastNote(SnapPast& p, int tic, const SnapPastPlace& at);

// [Kaori-Chani] Whether a teleport brought the player to their place at `tic`.
bool ComputePastLanded(const SnapPast& p, int tic);

// [Kaori-Chani] The place at a tic given in sixteenths, between two snapshots' where it falls
// there, as their slide draws it; a step a teleport made is the later's at once.
// False past the newest or before the oldest.
bool ComputePastAt(const SnapPast& p, int tic16, SnapPastPlace& out);

// [Kaori-Chani] A drawn player: the tic their place falls on, the units a tic they moved then, 0
// for one who stood, their number, and the place and history it was taken from.
struct SnapDrawnEntry
{
	double			tic;
	double			step;
	int				player;
	const SnapPast*	past;
	fixed_t			at[3];
};

// [Kaori-Chani] The tic a drawn place falls on along the player's own places, the nearest and then
// the newest, all of `out` but the player's number; false without a history.
bool ComputeDrawnPlace(const SnapPast& p, const fixed_t at[3], SnapDrawnEntry& out);

// [Kaori-Chani] The one tic a frame's moving players are taken as drawn on, how far apart theirs
// were, the most units it puts any of them off, and how many moved.
struct SnapDrawnFit
{
	double			tic;
	double			apart;
	double			offUnits;
	unsigned int	movers;
};

// [Kaori-Chani] The tic among theirs that puts them the fewest units off in all; false with none
// moving.
bool ComputeDrawnFit(const SnapDrawnEntry* e, unsigned int count, SnapDrawnFit& out);

// [Kaori-Chani] The move command's byte, for a client that answers snapshot `echoTic`: one more
// than the sixteenths back from the tic after it to the one its players were drawn on,
// SNAP_DRAWN_MOST at most and none for one drawn past that. It is never 0, which tells nothing.
BYTE ComputeDrawnByte(int echoTic, double drawnTic);

// [Kaori-Chani] The sixteenths back from the echo a byte tells, negative for one drawn past it.
int ComputeDrawnBehind(BYTE told);

// [Kaori-Chani] Whether a server takes a command's byte: its echo is the one the client now stands
// at, one equal to the last command's included, as a later fill draws nearer to the same tic.
bool ComputeDrawnTakes(unsigned int echoTic, int lastTic);

// [Kaori-Chani] A shooter's own places before each of their last commands, the newest first, and
// the most steps back of it a shot starts, which the rest reach.
static const int SNAP_OWN_PLACES = 3;
static const int SNAP_OWN_MOST = (SNAP_OWN_PLACES - 1) * SNAP_DRAWN_STEPS;
struct SnapOwnPast
{
	int		count;
	fixed_t	at[SNAP_OWN_PLACES][3];
};

// [Kaori-Chani] None held, so that no shot starts from before a teleport or a spawn.
void ComputeOwnReset(SnapOwnPast& p);
void ComputeOwnNote(SnapOwnPast& p, const fixed_t at[3]);

// [Kaori-Chani] The steps back the places held reach.
int ComputeOwnReach(const SnapOwnPast& p);

// [Kaori-Chani] The byte a command tells of a frame drawn `back` tics before it: the nearest step,
// within `reach`.
BYTE ComputeOwnByte(fixed_t back, int reach);

// [Kaori-Chani] The byte as read, -1 past a packet's end, held to SNAP_OWN_MOST.
BYTE ComputeOwnTaken(int told);

// [Kaori-Chani] From the newest place to the one `steps` before it along them, the oldest where
// they reach no further; false for no way at all.
bool ComputeOwnShift(const SnapOwnPast& p, int steps, fixed_t by[3]);

// [Kaori-Chani] The players a command can tell of, MAXPLAYERS.
static const int SNAP_DRAWN_PLAYERS = 64;

// [Kaori-Chani] What a move command tells: the byte for every player, 0 for nothing, how far
// before the command its last frame was drawn, for the shooter's own place, and by number the byte
// of each player the one for all doesn't suit, 0 for the rest.
struct SnapDrawnTold
{
	BYTE	all;
	BYTE	frame;
	BYTE	own[SNAP_DRAWN_PLAYERS];
};

// [Kaori-Chani] The bytes for a client that answers snapshot `echoTic`: `sharedTic`'s for all, and
// each player's own where that puts them off by more than the byte rounds, by their own history,
// as it does one who stopped or landed since it, too.
SnapDrawnTold ComputeDrawnTell(int echoTic, double sharedTic, const SnapDrawnEntry* e,
	unsigned int count);

// [Kaori-Chani] The byte that tells of `player`: their own, else the one for all.
BYTE ComputeDrawnToldOf(const SnapDrawnTold& t, int player);

// [Kaori-Chani] How many players have a byte of their own.
unsigned int ComputeDrawnOwn(const SnapDrawnTold& t);

// [Kaori-Chani] Takes one player's own byte as read from `shooter`'s packet, -1 past its end; one
// for no player, for the shooter, for a player already told of, or that tells nothing is left out.
bool ComputeDrawnKeep(SnapDrawnTold& t, int shooter, int player, int told);

// [Kaori-Chani] On the wire: the byte for all, the frame's, the count of players told apart, then
// each one's number and byte.
template <class Stream>
void WriteDrawnTold(Stream& stream, const SnapDrawnTold& t)
{
	stream.WriteByte(t.all);
	stream.WriteByte(t.frame);
	stream.WriteByte((int)ComputeDrawnOwn(t));
	for (int p = 0; p < SNAP_DRAWN_PLAYERS; ++p)
	{
		if (t.own[p] == 0)
			continue;
		stream.WriteByte(p);
		stream.WriteByte(t.own[p]);
	}
}

// [Kaori-Chani] Reads every entry the count announces, kept or not, so what follows is read from
// its own place; a packet cut off tells nothing from there on.
template <class Stream>
SnapDrawnTold ReadDrawnTold(Stream& stream, int shooter)
{
	SnapDrawnTold t = SnapDrawnTold();
	const int all = stream.ReadByte();
	t.all = (BYTE)((all > 0) ? all : 0);
	t.frame = ComputeOwnTaken(stream.ReadByte());
	const int count = stream.ReadByte();
	for (int k = 0; k < count; ++k)
	{
		const int player = stream.ReadByte();
		const int told = stream.ReadByte();
		ComputeDrawnKeep(t, shooter, player, told);
	}
	return t;
}

// [Kaori-Chani] A client's commands since a reset: those whose frame showed a moving player and how
// far behind the newest snapshot, and those with two or more, how far apart and off by one value;
// and those that told of one, the players told apart, in all and at the most, the commands past
// the byte's reach, and the most any player is off as told.
struct SnapDrawnStats
{
	unsigned int	shown, shared, told, clamped, own, ownMax;
	double			behindSum, apartSum, apartMax, offMax, toldOffMax;
};

void ComputeDrawnCount(SnapDrawnStats& s, const SnapDrawnFit& fit, int newestTic);

// [Kaori-Chani] What a command tells against the players its frame showed, read back as the server
// reads it; nothing with none moving and none told apart.
void ComputeDrawnCountTold(SnapDrawnStats& s, const SnapDrawnEntry* e, unsigned int count,
	int echoTic, const SnapDrawnTold& told);

// [Kaori-Chani] The counts as fua_csnap_drawn prints them.
void ComputeDrawnText(const SnapDrawnStats& s, char* text, unsigned int size);

// [Kaori-Chani] The tics from a frame drawn `frac` of the way through the tic that ended as
// `frameTic` began to the start of `commandTic`'s command.
fixed_t ComputeFrameBack(int commandTic, int frameTic, fixed_t frac);

}} // namespace zx::netsnapshot

#endif // __SNAP_DRAWNTIC_COMPUTE_H__
