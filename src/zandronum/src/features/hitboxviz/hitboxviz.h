// [MGOOOOOO] Debug hitbox / explosion-region overlay. Draws each actor's collision box, its attack
// box (HitRadius/HitHeight) when that differs, and the region an explosion actually damaged --
// client-side, drawn by the backend, and inert unless cheats are permitted.
//
// This header is the engine-facing surface; everything it needs is called from a handful of hooks
// (see features/hitboxviz/README.md). The geometry and bookkeeping live in computation/ so they are
// unit-tested off-engine.
// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO
#ifndef ZX_HITBOXVIZ_H
#define ZX_HITBOXVIZ_H

#include "doomtype.h"
#include "features/hitboxviz/computation/boxedges_compute.h"   // [rc4l] Vertex3
#include "features/hitboxviz/computation/ticboxes_compute.h"   // [MGOOOOOO] TicBoxRecord

class AActor;

namespace zx { namespace hitboxviz {

// --- renderer hooks --------------------------------------------------------

// [rc4l] One colour's edges as world-space line pairs, and the colour as 0xRRGGBB.
struct LineBatch
{
	const Vertex3 *verts;
	unsigned int count;
	unsigned int rgb;
};
// [rc4l] The collision boxes, the attack boxes and the blasts, drawn in that order.
enum { kLineBatches = 3 };

// [rc4l] The player's view's boxes: every thing in the given sectors (the walk's) seen from viewActor, and the live blasts.
void CollectBackendFrame(const void *viewActor, const int *sectorList, int count);

// [rc4l] What CollectBackendFrame gathered, the non-empty batches of it into out (kLineBatches long), whether they ignore depth, and the line width in pixels; how many.
int BackendLines(LineBatch *out, bool &xray, float &widthPx);

// --- explosion regions -----------------------------------------------------

// Records a blast for the next second or so. Fed by P_RadiusAttack directly when the local machine
// simulates the explosion, and by SVC2_DEBUGEXPLOSION when a client is being told about the
// server's authoritative one.
void PushBlast(fixed_t x, fixed_t y, fixed_t z, int distance, int fulldamagedistance);

// --- one-tic actors --------------------------------------------------------

// [MGOOOOOO] Offers an actor being destroyed, kept for its tic's frames when it was spawned in this same tic (no copy between tics ever held it); called from AActor::Destroy, in ticboxgame.cpp, the game half.
void NoteDestroyed(const AActor *thing);

// [MGOOOOOO] Hands a one-tic actor's record to the frames' store, through the handoff when a tic runs on the game thread.
void PushTicBox(const TicBoxRecord &box);

// [MGOOOOOO] Drops every recorded blast and one-tic actor, on level setup, so none is drawn on another level after a map change, reconnect or demo seek.
void ClearRecords();

// True when the server should be broadcasting explosion debug info -- i.e. sv_debugexplosions is on
// and cheats are enabled. Also gates the debug-only replication of the attack extent, so neither
// costs a production server anything. Server-side test; do not use it to decide whether to draw.
bool ServerDebugActive();

}} // namespace zx::hitboxviz

#endif // ZX_HITBOXVIZ_H
