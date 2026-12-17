// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Doruk-Aksoy
//
// Filename: mirrorcheck_compute.h
//
// Description: The range and sight checks a mirror runs as a Zandronum 3.3
// client ran them on its own copy, and how the jump one takes is followed.
// Pure: ghostactor.cpp and DoJump read the actor and its states and ask.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_MIRRORCHECK_COMPUTE_H__
#define __SNAP_MIRRORCHECK_COMPUTE_H__

// [Doruk-Aksoy] How an action's jump is followed.
enum
{
	SNAPJUMP_RUN = 0,		// the actor's own SetState, every action on the way run
	SNAPJUMP_MIRROR,		// a mirror's, only what MirrorSpawnAction lets it run
	SNAPJUMP_REFUSE,		// a mirror stays on its own chain
};

namespace zx { namespace netsnapshot {

// [Doruk-Aksoy] Whether a mirror runs a frame's action: a spawner's or a range or sight check's, whose parameters run no special.
bool ComputeMirrorRunsAction(bool bSpawner, bool bCheck, bool bParamsSafe);

// [Doruk-Aksoy] How a jump is followed: a mirror's only through its spawners, and never along a chain that ends, where SetState would destroy it.
int ComputeMirrorJump(bool bMirror, bool bChainLands);

}} // namespace zx::netsnapshot

#endif // __SNAP_MIRRORCHECK_COMPUTE_H__
