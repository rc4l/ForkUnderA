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


namespace zx { namespace netsnapshot {

// [Doruk-Aksoy] Whether a mirror runs a frame's action: a spawner's or a range or sight check's, whose parameters run no special.
bool ComputeMirrorRunsAction(bool bSpawner, bool bCheck, bool bParamsSafe);

// [Doruk-Aksoy] Whether a jump is taken: an actor's always, a mirror's only along a chain that lands, as SetState would destroy it at one that ends.
bool ComputeMirrorTakesJump(bool bMirror, bool bChainLands);

}} // namespace zx::netsnapshot

#endif // __SNAP_MIRRORCHECK_COMPUTE_H__
