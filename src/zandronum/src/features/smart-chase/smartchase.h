// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Flow maps that lead walking monsters to the players round walls.
#ifndef ZX_SMARTCHASE_H
#define ZX_SMARTCHASE_H

#include "basictypes.h"

#include <vector>

class AActor;
class FBoundingBox;
struct line_t;
struct sector_t;

namespace zx { namespace smartchase {

// [Doruk-Aksoy] One tic's share of building, before the thinkers.
void Tick();
// [Doruk-Aksoy] The level's lines are about to go.
void ForgetLevel();
// [Doruk-Aksoy] A floor or ceiling of the sector moved.
void SectorMoved(const sector_t *sector);
// [Doruk-Aksoy] A polyobject moved or turned within this box, both its places in it.
void PolyMoved(const FBoundingBox &area);
// [Doruk-Aksoy] Lines moved within this box, both their places in it.
void WallsMoved(const std::vector<int> &moved, const FBoundingBox &area);
// [Doruk-Aksoy] Lines, sectors or 3D floors are about to come or go, so the maps are made anew once no more did for a second.
void LevelRemade();
// [Doruk-Aksoy] Some line's blocking changed.
void LinesChanged();
// [Doruk-Aksoy] An actor activated a line, and when a player was sent elsewhere by one that sends monsters too, those may follow.
void PlayerCrossed(const line_t *line, const AActor *actor);

// [Doruk-Aksoy] A re-plan towards an offset: true when the map chose the direction and the monster took it, else the plain chase picks one, towards the map's way where that was blocked.
bool Turn(AActor *actor, fixed_t &deltax, fixed_t &deltay);
// [Doruk-Aksoy] The start of a chase call's movement: true when the monster gives way to another or waits for one it asked to, and moves no other way in this call.
bool Holds(AActor *actor);
// [Doruk-Aksoy] The monster is going away, and what is known of its waits with it.
void Forget(AActor *actor);
// [Doruk-Aksoy] P_SmartMove for a chase call, first turning a monster whose way bends here.
bool Step(AActor *actor);

// [Doruk-Aksoy] The walker lining up with a narrow gap, during its move alone.
extern const AActor *g_aimed;
void BendStep(int speed, fixed_t &deltax, fixed_t &deltay);
// [Doruk-Aksoy] Whether P_Move takes a step of its own shape for this walker, never longer than its speed.
inline bool Bend(const AActor *actor, int speed, fixed_t &deltax, fixed_t &deltay)
{
	if (g_aimed != actor)
		return false;
	BendStep(speed, deltax, deltay);
	return true;
}

#ifdef FUA_DIAGNOSTICS
// [Doruk-Aksoy] A chase call moved a walker from (oldx, oldy), which tells whether the links know the way it went.
void NoteWalk(AActor *actor, fixed_t oldx, fixed_t oldy);
#else
inline void NoteWalk(AActor *, fixed_t, fixed_t) {}
#endif

}} // namespace zx::smartchase

#endif // ZX_SMARTCHASE_H
