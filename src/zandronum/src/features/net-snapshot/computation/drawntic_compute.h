// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: drawntic_compute.h
//
// Description: Which tic a client's screen drew the others on, for the server
// to rewind its shots by: each side's history of where the players stood at
// each snapshot, the tic a drawn place falls on, the one value a fill's
// players share, and the byte a move command tells it in. Pure: capture.cpp
// holds the server's history, entities.cpp a client's, ghostactor.cpp takes
// the value from each fill, and unlagged.cpp rewinds by it.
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

// [Kaori-Chani] The place at a tic given in sixteenths, between two snapshots' where it falls
// there, as smoothing draws it; a step it lands at once, a teleport's or a far one, is the later's.
// False past the newest or before the oldest.
bool ComputePastAt(const SnapPast& p, int tic16, SnapPastPlace& out);

// [Kaori-Chani] A drawn player: the tic their place falls on, and the units a tic they moved then.
struct SnapDrawnEntry
{
	double	tic;
	double	step;
};

// [Kaori-Chani] The tic a drawn place falls on along the player's own places, the nearest and then
// the newest; false for one who stood, whom any tic puts right.
bool ComputeDrawnPlace(const SnapPast& p, const fixed_t at[3], SnapDrawnEntry& out);

// [Kaori-Chani] The one tic a fill's players are taken as drawn on, how far apart theirs were, and
// the most units it puts any of them off.
struct SnapDrawnFit
{
	double	tic;
	double	apart;
	double	offUnits;
};

// [Kaori-Chani] The tic among theirs that puts them the fewest units off in all; false for none.
bool ComputeDrawnFit(const SnapDrawnEntry* e, unsigned int count, SnapDrawnFit& out);

// [Kaori-Chani] The move command's byte, for a client that answers snapshot `echoTic`: one more
// than the sixteenths back from it to the tic its players were drawn on, SNAP_DRAWN_MOST at most
// and none for one drawn past it. It is never 0, which tells nothing.
BYTE ComputeDrawnByte(int echoTic, double drawnTic);

// [Kaori-Chani] The sixteenths back a byte tells.
int ComputeDrawnBehind(BYTE told);

// [Kaori-Chani] Whether a server takes a command's byte: its echo is the one the client now stands
// at, one equal to the last command's included, as a later fill draws nearer to the same tic.
bool ComputeDrawnTakes(unsigned int echoTic, int lastTic);

// [Kaori-Chani] A client's fills since a reset: those with a moving player and how far behind the
// newest snapshot they drew them, and those with two or more, how far apart and off by one value;
// and its commands that told of one, those past the byte's reach, and the most any told is off.
struct SnapDrawnStats
{
	unsigned int	fills, shared, told, clamped;
	double			behindSum, apartSum, apartMax, offMax, toldOffMax;
};

void ComputeDrawnCount(SnapDrawnStats& s, const SnapDrawnFit& fit, unsigned int count,
	int newestTic);

// [Kaori-Chani] A command's byte, `told` of `drawnTic`, against the players its fill drew, read
// back as the server reads it; nothing with none moving.
void ComputeDrawnCountTold(SnapDrawnStats& s, const SnapDrawnEntry* e, unsigned int count,
	int echoTic, double drawnTic, BYTE told);

// [Kaori-Chani] The counts as fua_csnap_drawn prints them.
void ComputeDrawnText(const SnapDrawnStats& s, char* text, unsigned int size);

}} // namespace zx::netsnapshot

#endif // __SNAP_DRAWNTIC_COMPUTE_H__
