// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: toldrender_compute.h
//
// Description: Which of a mirror's render fields (translation, render style,
// alpha) the server's told values moved since the mirror last took them, and
// when an owed alpha is written, so a client script's own write stands until
// the server's next one, as a legacy client's copy did; and a blend-flagged
// mirror's told looks kept by tic, and the tic it shows. Pure: ghostactor.cpp
// keeps what each mirror last took.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_TOLDRENDER_COMPUTE_H__
#define __SNAP_TOLDRENDER_COMPUTE_H__

#include "features/net-snapshot/format.h"	// SNAP_RS_*, DWORD, WORD

namespace zx { namespace netsnapshot {

// [Kaori-Chani] The render fields a mirror writes from what the server told.
enum
{
	SNAP_TOLD_TRANSLATION	= 1,
	SNAP_TOLD_STYLE			= 2,
	SNAP_TOLD_ALPHA			= 4,
	SNAP_TOLD_RENDER		= 7,
};

// [Kaori-Chani] The fields a told render word and exact alpha moved from those a mirror last took,
// every one for a mirror that took none yet, as a new or remade one.
unsigned int ComputeToldRender(bool bFresh, DWORD lastWord, DWORD word, WORD lastExact,
	WORD exact);

// [Kaori-Chani] Whether an owed alpha is written this frame: at once, or under +INTERPOLATEALPHA
// once the tic's held alpha is the told one, so the blend starts at a tic.
bool ComputeToldAlphaPaid(bool bOwed, bool bBlend, bool bTicHoldsTold);

// [Kaori-Chani] The looks a client script's own write of another player's keeps, a bit each.
enum
{
	SNAP_OWN_TRANSLATION	= 1,
	SNAP_OWN_STYLE			= 2,
	SNAP_OWN_ALPHA			= 4,
	SNAP_OWN_SCALEX			= 8,
	SNAP_OWN_SCALEY			= 16,
	SNAP_OWN_STENCIL		= 32,
};

// [Kaori-Chani] What the server tells of those looks, the class's where a props set names none.
struct SnapLooksTold
{
	DWORD	word;			// the render word
	WORD	exact;			// the exact alpha, 0 for none
	WORD	scaleX, scaleY;
	DWORD	stencil;		// 0xRRGGBB
};

// [Kaori-Chani] The looks of `own` a client keeps: each until what the server tells of it moves.
unsigned int ComputeOwnLooksLeft(unsigned int own, const SnapLooksTold& was,
	const SnapLooksTold& now);

// [MGOOOOOO] What a client's own script, or its A_FaceConsolePlayer, gave of a thing's place and heading, a bit each, x, y and z in a row.
enum
{
	SNAP_OWN_X		= 1,
	SNAP_OWN_Y		= 2,
	SNAP_OWN_Z		= 4,
	SNAP_OWN_ANGLE	= 8,
	SNAP_OWN_PITCH	= 16,
	SNAP_OWN_PLACE	= SNAP_OWN_X | SNAP_OWN_Y | SNAP_OWN_Z,
};

// [MGOOOOOO] The server's word on them, as sampled and before any smoothing.
struct SnapPoseTold
{
	fixed_t	at[3];
	DWORD	angle;
	fixed_t	pitch;
};

// [MGOOOOOO] The parts of `own` a client keeps, each until the server moves or turns the thing that way.
unsigned int ComputeOwnPoseLeft(unsigned int own, const SnapPoseTold& was, const SnapPoseTold& now);

// [Kaori-Chani] The looks a blend-flagged mirror's ring keeps, a bit each (netinterplooks).
enum
{
	SNAP_LOOK_ANGLE	= 1,
	SNAP_LOOK_PITCH	= 2,
	SNAP_LOOK_ALPHA	= 4,
	SNAP_LOOK_ROLL	= 8,
	SNAP_LOOK_SCALE	= 16,
};

// [Kaori-Chani] The tics a ring keeps, the last that told any look.
static const unsigned int SNAP_LOOKS_RING = 8;

// [Kaori-Chani] One tic's told looks, dated by the game tic of the record or props set told on.
struct SnapToldLook
{
	int				tic;
	unsigned int	mask;		// SNAP_LOOK_* told on this tic
	DWORD			angle, roll;
	fixed_t			pitch, alpha, scaleX, scaleY;
};

// [Kaori-Chani] A flagged mirror's told looks, oldest first.
struct SnapToldLooks
{
	SnapToldLook	e[SNAP_LOOKS_RING];
	unsigned int	count;
};

// [Kaori-Chani] Keeps a told look in tic order, onto its tic's entry where one is kept, a full ring
// dropping its oldest, or the look itself where it is older than all the ring keeps.
void ComputeLooksTell(SnapToldLooks& r, const SnapToldLook& told);

// [Kaori-Chani] The newest entry telling `field` at or before `tic`, -1 for none.
int ComputeLooksPick(const SnapToldLooks& r, int tic, unsigned int field);

// [Kaori-Chani] The lag a looks tic keeps behind the model's tic less one, in its mean residuals.
static const double SNAP_LOOKS_SPREADS = 3.0;

// [Kaori-Chani] The lag a looks tic keeps behind the newest record with no trusted model, near a
// LAN's trusted target, so the tic trust arrives steps on in its band (c44k).
static const double SNAP_LOOKS_UNTRUSTED_LAG = 1.5;

// [Kaori-Chani] How far a looks tic may run ahead of its target before it holds, and fall behind
// before it catches up, in tics: a catch-up skips tics a client never shows, so it waits longer.
static const double SNAP_LOOKS_AHEAD = 0.5;
static const double SNAP_LOOKS_BEHIND = 3.0;

// [Kaori-Chani] The tic a client tic shows: on from the last by the client tics since while in a
// band about the model's less one and its spread's lag, else the newest's less a lag, in the ring's
// reach; never back.
int ComputeLooksTic(int shownTic, bool bShown, int ticsSince, bool bModel, double modelTic,
	double spreadTics, int newestTic);

}} // namespace zx::netsnapshot

#endif
