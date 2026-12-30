// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: earlycall_compute.h
//
// Description: What becomes of a call that arrives before the mirror its actor
// names, a script's activator or a camera: whether it waits, which waiting
// calls a later one replaces, and at each drain whether it runs on the actor
// now found, runs with none, or keeps waiting. Pure: ghostactor.cpp holds the
// queue and asks these at the parse and the drain.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_EARLYCALL_COMPUTE_H__
#define __SNAP_EARLYCALL_COMPUTE_H__

namespace zx { namespace netsnapshot {

// [Kaori-Chani] The queue's bounds: its entries, and the client tics and applied stream frames a
// call waits, both of which must pass, so neither a stalled renderer nor a tic burst expires it.
constexpr unsigned int kSnapEarlyCallMax = 64;
constexpr unsigned int kSnapEarlyCallTics = 35;
constexpr unsigned int kSnapEarlyCallFrames = 35;
// [Kaori-Chani] The client tics a call made before the first snapshot waits for that one.
constexpr unsigned int kSnapEarlyJoinTics = 1050;

// [Kaori-Chani] A call runs now as it would have, waits, or runs now because the queue is full.
enum SnapEarlyCallQueue { kSnapEarlyRunNow = 0, kSnapEarlyWait, kSnapEarlyRefused };

// [Kaori-Chani] A call waits when its parse found nothing for a named id (`unresolved`) and the
// queue holds fewer than kSnapEarlyCallMax.
SnapEarlyCallQueue ComputeEarlyCallQueue(bool unresolved, unsigned int queued);

// [Kaori-Chani] Whether a call made with `newKey` drops a waiting call with `waitingKey`: the same
// key, never 0, so the last call of a kind wins, a camera's, and an unkeyed call replaces none.
bool ComputeEarlyCallSuperseded(unsigned int waitingKey, unsigned int newKey);

// [Kaori-Chani] What a waiting call does at a drain: keep waiting, run on its actor, or run with
// no activator because its id left, snapshot traffic stopped or both bounds passed.
enum SnapEarlyCallFate { kSnapEarlyKeep = 0, kSnapEarlyFound, kSnapEarlyLeft, kSnapEarlyExpired };

// [Kaori-Chani] The fate of a call that has waited `tics` client tics and `frames` applied stream
// frames: an actor found wins, then a departure, then traffic stopping (`streaming` false), when
// no mirror can enter and no frame can count, then the bounds.
// [Kaori-Chani] One made before traffic began (`joining`) waits for it, up to kSnapEarlyJoinTics.
SnapEarlyCallFate ComputeEarlyCallFate(bool found, bool left, bool streaming, bool joining,
	unsigned int tics, unsigned int frames);

}} // namespace zx::netsnapshot

#endif // __SNAP_EARLYCALL_COMPUTE_H__
