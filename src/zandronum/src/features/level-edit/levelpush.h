// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] What stands where the map changed: carried with a sector that moved, pushed on by a wall that did.

#ifndef ZX_LEVELPUSH_H
#define ZX_LEVELPUSH_H

#include <vector>

#include "features/level-edit/computation/localtree_compute.h"
#include "features/level-edit/computation/wallpush_compute.h"
#include "r_defs.h"
#include "features/level-edit/levelfollow.h"

class AActor;

namespace zx { namespace leveledit {

// [Doruk-Aksoy] An actor to carry with the sector it stands on.
struct Rider
{
	AActor *actor;
	int group;      // [Doruk-Aksoy] which of the moved
	bool carried;   // [Doruk-Aksoy] whether there was room for it to go along
};
std::vector<Rider> FindRiders(const std::vector<MovedGroup> &moved);
void Carry(std::vector<Rider> &riders, const std::vector<MovedGroup> &moved);

// [Doruk-Aksoy] How far moved sectors have carried an actor in all, by its render id: walls are drawn where they are now, so a view on board goes that far at once and eases only what it moved itself.
struct Ride
{
	fixed_t x, y;
	angle_t angle;
};
Ride RideOf(unsigned int id);
void ForgetRides();

// [Doruk-Aksoy] Where the map changed: all a wall passed over, with the wall, or the ground of a sector added or removed, with line -1.
struct SweptWall
{
	Box box;
	int line;
	MovedWall wall;
};
std::vector<SweptWall> FindSweptWalls(const MapModel &model, const std::vector<Point> &taken, const std::vector<TreeMove> &moves);

// [Doruk-Aksoy] Whether an actor's square meets any of them.
bool MeetsAny(const AActor *actor, const std::vector<SweptWall> &walls);

// [Doruk-Aksoy] Every one of the actors that meets one learns its floor and ceiling anew, and what a wall moved into is pushed ahead of it, with those in the way.
void PushClear(const std::vector<AActor *> &actors, const std::vector<SweptWall> &walls, const std::vector<Rider> &riders, const std::vector<MovedGroup> &moved);

}} // namespace zx::leveledit

#endif
