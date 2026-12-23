// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Doruk-Aksoy
//
// Filename: clientsetup_compute.h
//
// Description: The ClientSetup state label: which of its frames make the
// walk each client copy runs once, and which copies run it at their first
// tick. Pure: clientsetup.cpp reads the states and runs the walk.
//
//-----------------------------------------------------------------------------

#ifndef ZX_CLIENTSETUP_COMPUTE_H
#define ZX_CLIENTSETUP_COMPUTE_H

namespace zx { namespace clientsetup {

// [Doruk-Aksoy] The most frames a walk takes, a label of zero-tic frames that never ends included.
static const int kMaxFrames = 32;

// [Doruk-Aksoy] One frame from the label on, as the walk reads it.
struct SetupFrame
{
	bool	bTimed;			// it has tics, or a random range
	bool	bFlows;			// Stop, Wait, Loop or Goto ends it, or the next frame is not the one after it
	bool	bOtherLabel;	// another state label of the class starts at it
	bool	bInherited;		// the class took it from an ancestor, whose own pass decides it
};

// [Doruk-Aksoy] The walk: how many frames run, and whether those frames are the label's alone, so their actions run nowhere else.
struct SetupWalk
{
	int		frames;
	bool	bOwnsFrames;
};

// [Doruk-Aksoy] From the label's first frame through zero-tic ones, ending after a timed or flowing frame and before another label's.
SetupWalk ComputeSetupWalk(const SetupFrame *pFrames, int count);

// [Doruk-Aksoy] Whether the walk marks this frame as the label's alone: never an ancestor's, which other labels of that ancestor may share.
bool ComputeMarksFrame(const SetupWalk &walk, const SetupFrame &frame);

// [Doruk-Aksoy] How a new copy runs the walk at its first tick.
enum SetupRun
{
	kRunNone = 0,	// not here: a server, a mirror (run from its first record) or a legacy client's copy of a server actor
	kRunAll,		// every action, as single player and a client's own actors run their states
};

// [Doruk-Aksoy] Single player and a client's own copies (cosmetic, client-side only) run it at their first tick; a dedicated server never does.
SetupRun ComputeSetupAtFirstTick(bool bServer, bool bClientMode, bool bMirror, bool bHasNetId);

}} // namespace zx::clientsetup

#endif
