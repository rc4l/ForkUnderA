// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The render copy's actors: one value record per actor, taken between tics in thinker order, so the renderer draws actors without holding a live one.

#ifndef ZX_GAMECOPY_ACTORS_H
#define ZX_GAMECOPY_ACTORS_H

#include "actor.h"
#include "features/gamecopy/computation/cullpoint_compute.h"
#include "features/own-eye/computation/owneye_compute.h"   // [Doruk-Aksoy] Place
#include "features/portals/computation/portals_compute.h"   // [Doruk-Aksoy] PortalHorizonKind

namespace zx { namespace gamecopy {

// [rc4l] An actor as the renderer reads it, its members declared once in fields.h.
struct ActorRecord
{
#define ZX_ACTOR_FIELD(member) decltype(AActor::member) member;
#define ZX_ACTOR_DERIVED(type, member) type member;
#include "features/gamecopy/fields.h"
#undef ZX_ACTOR_FIELD
#undef ZX_ACTOR_DERIVED
};

// [rc4l] Fills a record from a live actor, for the copy and for GL's code that shares a helper with the backend.
void TakeActor(AActor &live, ActorRecord &out);

// [Doruk-Aksoy] A new render id from the actors' own count, for a record with no live actor (features/effects).
unsigned int NextSerial();

// [Doruk-Aksoy] Records no live actor holds (features/effects installs them), appended at each fill: how many to try, and the n-th, false to skip it.
void SetExtraActorSource(int (*count)(), bool (*take)(int n, ActorRecord &out));
// [Doruk-Aksoy] Called once per drawn frame on the main thread, after any fill and before the views, a tic perhaps in flight (features/net-snapshot installs it); it may only pose records and read nothing the game thread writes.
void SetFramePoseSource(void (*pose)());
// [Doruk-Aksoy] Inside the pose source's call, record index (id as the fill took it) drawn at x, y, z and angle until the next fill; false outside the call or for a record the last fill does not hold with that id.
bool PoseRecord(int index, unsigned int id, fixed_t x, fixed_t y, fixed_t z, angle_t angle);

// [rc4l] The actors of the last fill, in thinker order.
const ActorRecord *Actors(int &count);
// [Doruk-Aksoy] Each record's frustum test inputs, in record order, written as the record is taken.
const ActorCullPoint *ActorCullPoints(int &count);
// [rc4l] Record n of the last fill, NULL for none.
const ActorRecord *Record(int n);
// [rc4l] A record's index in the last fill, -1 for one not in it.
int IndexOf(const ActorRecord *r);
// [rc4l] The record the last fill took of a live actor, NULL for none, the actor only named and its record looked up.
const ActorRecord *RecordOf(const AActor *actor);
// [rc4l] The live actor a record names, for an interface that takes one and looks its record up again; never read through.
inline AActor *LiveOf(const ActorRecord *r) { return r != NULL ? static_cast<AActor *>(const_cast<void *>(r->who)) : NULL; }
// [rc4l] The record of the actor with this id in the last fill, NULL (counted in copy/stale_ids) when it is gone.
const ActorRecord *RecordById(unsigned int id);
// [rc4l] The tic the copy was taken at, -1 before the level's first fill.
int CopyTic();
// [rc4l] Which level the copy is of, a count that moves on with each level started.
int CopyLevel();
// [Doruk-Aksoy] Fills since the start, which moves on with every fill, so a reader can tell a new fill from the one it last read.
unsigned FillCount();
// [Doruk-Aksoy] The records of the last fill whose model reaches past their radius, in record order.
const int *WideActors(int &count);
// [Doruk-Aksoy] The records of the last fill whose model reaches at all (ComputeReachIsSome), extra records included, in record order.
const int *ReachingActors(int &count);
// [Doruk-Aksoy] The records of the last fill that go with the local player's body (features/own-eye), in record order.
const int *CarriedActors(int &count);
// [Doruk-Aksoy] Record index (id as the fill took it) drawn from one place to another over the tic until the next fill, its cull point with it; the main thread's, before a frame's views.
void PoseEnds(int index, unsigned int id, const zx::owneye::Place &from, const zx::owneye::Place &to);
// [rc4l] The first record in a sector's actor list, as its thinglist orders them, -1 for none.
int FirstActorIn(const sector_t *sector);
// [rc4l] The record of the sky viewpoint a sector's floor or ceiling shows, as GetSkyBox finds it, -1 for none.
int SkyBoxOf(const sector_t *sector, int plane);
// [Doruk-Aksoy] The record of the skybox a wall copying sector portal slot `slot` shows, -1 for the plain sky.
int WallSkyBoxOf(unsigned slot);
// [Doruk-Aksoy] The EE plane or horizon portal a plane or a slot opens onto: how it is drawn, and its origin sector's index.
struct PortalHorizon
{
	zx::portaltable::PortalHorizonKind kind;
	int origin;
};
PortalHorizon PlaneHorizonOf(const sector_t *sector, int plane);
PortalHorizon SlotHorizonOf(unsigned slot);
// [rc4l] The record of the level's default sky viewpoint, -1 for none.
int DefaultSkyBox();
// [rc4l] GetBobOffset for a record, ticfrac of the way through its tic.
fixed_t BobOffset(const ActorRecord &a, fixed_t ticfrac);

}} // namespace zx::gamecopy

#endif // ZX_GAMECOPY_ACTORS_H
