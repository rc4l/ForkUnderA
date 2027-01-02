// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The local player's view drawn from their own move while the rest of its tic still runs on the game thread, and what they carry drawn with it (README.md).

#ifndef ZX_OWNEYE_H
#define ZX_OWNEYE_H

#include "features/own-eye/computation/owneye_compute.h"
#include "features/portals/computation/portalviewpath_compute.h"

#include <vector>

class AActor;

namespace zx { namespace owneye {

// [Doruk-Aksoy] The handoff, right before a tic starts on the game thread: whether this one gives its eye early.
void Arm();
// [Doruk-Aksoy] The handoff, with the tic finished: an eye no frame took is taken, and view events of a tic that gave none are done.
void TakeBack();

// [Doruk-Aksoy] APlayerPawn::Tick's end: the local player's own move is made, so their eye is given to the frames beside this tic.
void Moved(const AActor *pawn);
// [Doruk-Aksoy] A view reset or portal crossing made by the local player's own move, kept to go with its eye; false for the caller to do as it always does.
bool KeepReset();
bool KeepCrossing(unsigned int viewer, const zx::portaltable::PortalViewCrossing &crossing);
// [Doruk-Aksoy] A script put an actor somewhere, which matters when it is the local player after their move.
void Placed(const AActor *actor);

// [Doruk-Aksoy] The main thread, once per drawn frame before its views: the tic's eye taken, waited for a moment, and the copy's records of what goes with it moved.
void PrepareFrame();
// [Doruk-Aksoy] What turns with the player turned to the way this frame's view faces, which the mouse moves between tics.
void TurnRiders(unsigned int facing);
// [Doruk-Aksoy] The view's next start is its end, as R_ResetViewInterpolation does between tics.
void NoteReset();

// [Doruk-Aksoy] The ends this frame's view from the local player's eyes is drawn between, NULL when it comes from the copy as any other.
struct View
{
	Track track;
	unsigned serial;    // [Doruk-Aksoy] moves on with each tic's eye, so its crossings are added once
	int turnsFrom;      // [Doruk-Aksoy] the first tic whose turn is not in the track's end yet
	std::vector<zx::portaltable::PortalViewCrossing> crossings;
};
const View *ViewFor(int record);

}} // namespace zx::owneye

#endif // ZX_OWNEYE_H
