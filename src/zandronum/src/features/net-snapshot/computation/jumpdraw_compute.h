// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: jumpdraw_compute.h
//
// Description: The synced A_Jump draw: on a snapshot server A_Jump's roll is
// a hash of the actor's net id, the server tic and the call's number within
// that tic, so a mirror reaching the state draws the same branch. Pure:
// capture.cpp counts the calls, and ghostactor.cpp names a mirror's tic.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_JUMPDRAW_COMPUTE_H__
#define __SNAP_JUMPDRAW_COMPUTE_H__

namespace zx { namespace netsnapshot {

// [Kaori-Chani] A stand-in for pr_cajump's 0-255, from the net id, the server tic, the call's
// number within that tic and which of its two draws.
unsigned int ComputeJumpDraw(unsigned int id, int tic, unsigned int call, unsigned int draw);

// [Kaori-Chani] A_Jump's pick from its two draws, as stock rolls: the jump's parameter index (2 or
// more), or 0 where it stays.
int ComputeJumpPick(int count, int maxchance, unsigned int chanceDraw, unsigned int pickDraw);

// [Kaori-Chani] The call's number within its tic, the slot moved to `tic` and counted on, as
// both ends count one actor's A_Jump calls.
unsigned int ComputeJumpCall(int & slotTic, unsigned char & slotCalls, int tic);

// [Doruk-Aksoy] The calls a frame's run numbers on the server: one for an A_Jump of its own, or a { } block's, where it is numbered, and each A_Jump it makes.
int ComputeFrameJumpCalls(bool bJump, bool bBlockNumbered, int blockJumps);

// [Doruk-Aksoy] Counts `calls` calls of tic that a mirror refused, so its next draw takes the server's number.
void ComputeSkipJumpCalls(int & slotTic, unsigned char & slotCalls, int tic, int calls);

// [Kaori-Chani] A random() among a synced A_Jump's parameters: the roll-th of its call's rolls, of
// 0 to mod - 1 under a salt of its own, so it draws apart from the jump's two draws.
unsigned int ComputeJumpRoll(unsigned int id, int tic, unsigned int call, unsigned int roll,
	unsigned int mod);

}} // namespace zx::netsnapshot

#endif // __SNAP_JUMPDRAW_COMPUTE_H__
