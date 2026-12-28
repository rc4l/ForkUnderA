// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] A held actor (features/actor-hold) on a snapshot server: when a client owes its state again, the age sent, and how its mirror stands and goes on.

#ifndef ZX_HELDACTOR_COMPUTE_H
#define ZX_HELDACTOR_COMPUTE_H

namespace zx { namespace netsnapshot {

// [Doruk-Aksoy] A held mirror's tics left: the record's, at least 1, and -1 for a state without end.
int ComputeMirrorHoldTics(int recordTics, int stateTics);

// [Doruk-Aksoy] Whether a client still owes the state it holds since a hold began or ended on `edge`, by frames that wrap at 16 bits, 0 for none.
bool ComputeHoldOwesState(unsigned short edge, unsigned short toldAt);

// [Doruk-Aksoy] The capture frame that finds a hold begun or ended, as its low word, never 0.
unsigned short ComputeHoldEdge(unsigned int frame);

// [Doruk-Aksoy] A state's age without the tics it was held in it, 0 while held, as those left are then told as they stand.
int ComputeUnheldAge(int age, int heldTics, bool held);

// [Doruk-Aksoy] The tics a released mirror runs at once, by the clock tics it would leave the record's state on and the server does (-1 for unknown); -1 where that says nothing.
int ComputeReleasedRun(int mirrorLeaves, int recordLeaves);

}} // namespace zx::netsnapshot

#endif // ZX_HELDACTOR_COMPUTE_H
