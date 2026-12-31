// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// Description: A held actor (features/actor-hold) on a snapshot server: when a client is owed its
// state again, the age sent, and how its mirror stands and goes on. Pure: capture.cpp,
// clienttrack.cpp and ghostactor.cpp ask it.
//

#ifndef ZX_HELDACTOR_COMPUTE_H
#define ZX_HELDACTOR_COMPUTE_H

namespace zx { namespace netsnapshot {

// [Doruk-Aksoy] A held mirror's tics left: the record's, at least 1, and -1 for a state without end.
int ComputeMirrorHoldTics(int recordTics, int stateTics);

// [Doruk-Aksoy] An id's count of holds begun and ended, one more where its actor's last capture found it the other way.
unsigned short ComputeHoldEdge(unsigned short edge, bool sameActor, bool wasHeld, bool held);

// [Doruk-Aksoy] Whether a client is owed the state again, `told` being the count its last told state went out with.
bool ComputeHoldOwesState(unsigned short edge, unsigned short told);

// [Doruk-Aksoy] Whether a mirror flagged held stands still, which one told dead since its flags came doesn't.
bool ComputeMirrorHeld(bool flagged, bool died, int diedTic, int flagsTic);

// [MGOOOOOO] Whether a mirror whose actor left while it was told as held runs its last frames, `end` tics from where it stood: within the `told` tics in which the server tells of a removal (SNAP_LAST_WITHIN), and where it doesn't, as of an item picked up, within those unheard before the leave.
bool ComputeHeldRunsLast(int end, int told, bool removalTold, int unheard);

// [Doruk-Aksoy] A state's age without the tics it was held in it, 0 while held, as those left are then told as they stand.
int ComputeUnheldAge(int age, int heldTics, bool held);

// [MGOOOOOO] Whether a new mirror of a held actor has the effects of its state behind it, whose record tells no age: its first tic's run made them (ran), or its actor is older than the `owed` tics a client makes up for, 0 for older than told.
bool ComputeHeldStateRan(bool newMirror, bool ran, int spawnAge, int owed);

// [Doruk-Aksoy] The tics a released mirror runs at once, by the clock tics it would leave the record's state on and the server does (-1 for unknown); -1 where that says nothing.
int ComputeReleasedRun(int mirrorLeaves, int recordLeaves);

// [Doruk-Aksoy] The tics a released mirror stays in the record's state, which it stands in, where the server went round a loop back into it and so leaves it later; -1 where it runs on by itself.
int ComputeLappedStay(int mirrorLeaves, int recordLeaves, int clock);

}} // namespace zx::netsnapshot

#endif // ZX_HELDACTOR_COMPUTE_H
