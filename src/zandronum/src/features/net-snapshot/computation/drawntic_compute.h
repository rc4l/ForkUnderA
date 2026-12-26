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
// may be drawn up to two tics on from the newest snapshot.
static const int SNAP_DRAWN_AHEAD = 2 * SNAP_DRAWN_STEPS;

// [Kaori-Chani] The tics a client drew everyone at by the guess two tics on, their own record being
// late: bit `k` for the tic `k` before `top`.
struct SnapAhead
{
	int				top;
	unsigned int	bits;
};
// [Kaori-Chani] How many of them a command tells, all but the last of the tics its byte reaches.
static const int SNAP_AHEAD_TICS = 16;

void ComputeAheadNote(SnapAhead& a, int tic);
bool ComputeAheadIs(const SnapAhead& a, int tic);

// [Kaori-Chani] The word a command that answers snapshot `echoTic` tells them in, two tics past it
// being its first bit, and the tics a word tells.
WORD ComputeAheadWord(const SnapAhead& a, int echoTic);
SnapAhead ComputeAheadOf(int echoTic, WORD word);

// [Kaori-Chani] Where a player stood at a snapshot, as the wire rounds it, whether a teleport
// brought them there, and where the same record has them a tic later; for one who hangs, `hang`
// tall by the record, both heights are turned over (ComputeStandTurn).
struct SnapPastPlace
{
	fixed_t	x, y, z;
	fixed_t	height;
	bool	bLanded;
	fixed_t	ahead[3];
	fixed_t	hang;		// 0 for one who doesn't
	bool	bCorpse;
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

// [Kaori-Chani] The place at `tic`, over one noted for it before, whose landing stands, and goes no
// further on; one older than the newest is left out, as the place would be a later tic's. One who
// hangs where the newest stood, or the other way, has landed.
void ComputePastNote(SnapPast& p, int tic, const SnapPastPlace& at);

// [Kaori-Chani] The height one who hangs is turned over and back by, else 0: `height`, the body's,
// so their top stays as they crouch, but for a corpse its record's, as its body may have another.
fixed_t ComputePastHang(const SnapPastPlace& at, fixed_t height);

// [Kaori-Chani] The same by the place held at `tic`, else the newest, for one looked for there.
fixed_t ComputePastHangAt(const SnapPast& p, int tic, fixed_t height);

// [Kaori-Chani] Whether a teleport brought the player to their place at `tic`.
bool ComputePastLanded(const SnapPast& p, int tic);

// [Kaori-Chani] The place at a tic given in sixteenths, between two snapshots' where it falls
// there, as their slide draws it, those of `ahead` being the record before's a tic later; a step a
// teleport made is the later's at once. False past the newest or before the oldest.
bool ComputePastAt(const SnapPast& p, int tic16, SnapPastPlace& out,
	const SnapAhead& ahead = SnapAhead());

// [Kaori-Chani] A drawn player: the tic their place falls on, the units a tic they moved then, 0
// for one who stood, their number, the place and history it was taken from, and whether by their
// own records alone, as one who landed on a tic of `ahead`.
struct SnapDrawnEntry
{
	double			tic;
	double			step;
	int				player;
	const SnapPast*	past;
	fixed_t			at[3];
	bool			bOwnTics;
};

// [Kaori-Chani] The tic a drawn place falls on along the player's own places, the nearest and then
// the newest, all of `out` but the player's number; false without a history.
bool ComputeDrawnPlace(const SnapPast& p, const fixed_t at[3], SnapDrawnEntry& out,
	const SnapAhead& ahead = SnapAhead());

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
// before the command its last frame was drawn, for the shooter's own place, the word of the tics
// drawn ahead, and by number the byte of each player the one for all doesn't suit, 0 for the rest,
// and whether that is by their own records alone.
struct SnapDrawnTold
{
	BYTE	all;
	BYTE	frame;
	WORD	ahead;
	BYTE	own[SNAP_DRAWN_PLAYERS];
	bool	bOwnTics[SNAP_DRAWN_PLAYERS];
};

// [Kaori-Chani] The bytes for a client that answers snapshot `echoTic`: `sharedTic`'s for all, and
// each player's own where that puts them off by more than the byte rounds, by their own history,
// as it does one who stopped or landed since it, too.
SnapDrawnTold ComputeDrawnTell(int echoTic, double sharedTic, const SnapDrawnEntry* e,
	unsigned int count, const SnapAhead& ahead = SnapAhead());

// [Kaori-Chani] The byte that tells of `player`: their own, else the one for all; and the tics
// drawn ahead that go with it.
BYTE ComputeDrawnToldOf(const SnapDrawnTold& t, int player);
SnapAhead ComputeDrawnAheadOf(const SnapDrawnTold& t, int echoTic, int player);

// [Kaori-Chani] How many players have a byte of their own.
unsigned int ComputeDrawnOwn(const SnapDrawnTold& t);

// [Kaori-Chani] Takes one player's own byte as read from `shooter`'s packet, -1 past its end; one
// for no player, for the shooter, for a player already told of, or that tells nothing is left out.
bool ComputeDrawnKeep(SnapDrawnTold& t, int shooter, int player, int told, bool bOwnTics = false);

// [Kaori-Chani] The top bit of the frame's byte, where the word follows it, and of a player's
// number, where their byte is by their own records alone: neither value comes near it.
static const int SNAP_DRAWN_FLAG = 0x80;

// [Kaori-Chani] On the wire: the byte for all, the frame's, the word of the tics drawn ahead where
// there are any, the count of players told apart, then each one's number and byte.
template <class Stream>
void WriteDrawnTold(Stream& stream, const SnapDrawnTold& t)
{
	stream.WriteByte(t.all);
	stream.WriteByte(t.frame | (t.ahead ? SNAP_DRAWN_FLAG : 0));
	if (t.ahead)
	{
		stream.WriteByte(t.ahead & 0xFF);
		stream.WriteByte(t.ahead >> 8);
	}
	stream.WriteByte((int)ComputeDrawnOwn(t));
	for (int p = 0; p < SNAP_DRAWN_PLAYERS; ++p)
	{
		if (t.own[p] == 0)
			continue;
		stream.WriteByte(p | (t.bOwnTics[p] ? SNAP_DRAWN_FLAG : 0));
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
	const int frame = stream.ReadByte();
	const bool bAhead = (frame > 0) && (frame & SNAP_DRAWN_FLAG);
	t.frame = ComputeOwnTaken(bAhead ? (frame & ~SNAP_DRAWN_FLAG) : frame);
	if (bAhead)
	{
		const int low = stream.ReadByte();
		const int high = stream.ReadByte();
		t.ahead = (WORD)((high >= 0) ? (low | (high << 8)) : 0);
	}
	const int count = stream.ReadByte();
	for (int k = 0; k < count; ++k)
	{
		const int player = stream.ReadByte();
		const int told = stream.ReadByte();
		const bool bOwnTics = (player > 0) && (player & SNAP_DRAWN_FLAG);
		ComputeDrawnKeep(t, shooter, bOwnTics ? (player & ~SNAP_DRAWN_FLAG) : player, told,
			bOwnTics);
	}
	return t;
}

// [Kaori-Chani] A client's commands since a reset: those whose frame showed a moving player and how
// far behind the newest snapshot, and those with two or more, how far apart and off by one value;
// and those that told of one, the players told apart, in all and at the most, the commands past
// the byte's reach, those on a tic drawn ahead, and the most any player is off as told.
struct SnapDrawnStats
{
	unsigned int	shown, shared, told, clamped, own, ownMax, ahead;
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
