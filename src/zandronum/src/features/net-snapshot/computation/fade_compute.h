// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: fade_compute.h
//
// Description: An actor's alpha moving on its own, AActor::Tick's visibility
// pulse and stealth fade, as one anchor: the kind, the direction, a server tic
// and the exact alpha then. The server keeps an anchor while the alpha stays
// on its path and the render word holds the anchor's alpha; each mirror steps
// the alpha from the anchor to its newest server tic. Pure: capture.cpp keeps
// the anchors and ghostactor.cpp draws them.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_FADE_COMPUTE_H__
#define __SNAP_FADE_COMPUTE_H__

namespace zx { namespace netsnapshot {

// [Kaori-Chani] AActor::Tick's steps in 16.16: the pulse's either way, the stealth fade's both.
constexpr int kSnapFadeOpaque = 0x10000;
constexpr int kSnapFadePulseFloor = 0x4000;
constexpr int kSnapFadePulseStep = 0x800;
constexpr int kSnapFadeStealthIn = 2 * 0x10000 / 35;
constexpr int kSnapFadeStealthOut = 3 * 0x10000 / 35 / 2;
// [Kaori-Chani] A pulse's period once it has bounced: down from opaque to its floor and back up.
constexpr int kSnapFadePulsePeriod =
	2 * (kSnapFadeOpaque - kSnapFadePulseFloor) / kSnapFadePulseStep;

// [Kaori-Chani] The most tics between two captures an alpha's change still counts as moving over,
// as a catch-up runs several tics before one capture (c44d10b).
constexpr int kSnapFadeMoveGap = 35;

// [Kaori-Chani] What moves an actor's alpha: nothing, FX_VISIBILITYPULSE, or MF_STEALTH.
enum SnapFadeKind { kSnapFadeNone = 0, kSnapFadePulse, kSnapFadeStealth };

// [Kaori-Chani] One anchor: the kind, the direction (-1, 0 or 1), a server tic and its exact alpha.
struct SnapFade
{
	int		kind;
	int		dir;
	int		tic;
	int		alpha;
};

// [Kaori-Chani] The server's per-actor track: the anchor held, and the alpha at the last tic seen.
struct SnapFadeTrack
{
	SnapFade	held;
	int			lastAlpha;
	int			lastTic;
};

// [Kaori-Chani] The kind an actor's flags run, the pulse first as Tick tests it.
SnapFadeKind ComputeFadeKind(bool bPulse, bool bStealth);

// [Kaori-Chani] A visdir as the kind reads it: the pulse falls on any but a rise, the fade's sign.
int ComputeFadeDir(int kind, int visdir);

// [Kaori-Chani] The alpha and direction `elapsed` tics after an anchor, stepped as Tick steps them,
// `floor` being the stealth fade's (StealthAlpha); the anchor's own before it.
void ComputeFadeAt(const SnapFade & f, int elapsed, int floor, int & alpha, int & dir);

// [Kaori-Chani] One capture of the server's track: the anchor kept while the alpha is where it
// leads, a new one where it moved since the capture before, else none, as on a frozen level.
void ComputeFadeTrack(SnapFadeTrack & t, int kind, int visdir, int alpha, int tic, int floor);

// [Kaori-Chani] The alpha the render word carries: a held anchor's, else the live one.
int ComputeFadeWordAlpha(const SnapFadeTrack & t, int alpha);

// [Kaori-Chani] A mirror's tics since an anchor at the server tic its animation is at, which is the
// mirror clock less the tics since `lowTic`, that tic's low 16 bits.
int ComputeFadeElapsed(int clock, unsigned int lowTic, int anchorTic);

}} // namespace zx::netsnapshot

#endif // __SNAP_FADE_COMPUTE_H__
