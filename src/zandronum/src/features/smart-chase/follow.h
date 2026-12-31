// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] One monster on its route, as follow.cpp turns it and crowd.cpp settles it with the others in its way.
#ifndef ZX_SMARTCHASE_FOLLOW_H
#define ZX_SMARTCHASE_FOLLOW_H

#include "features/smart-chase/computation/sightlines_compute.h"
#include "features/smart-chase/maps.h"

#include <cstdint>

class AActor;

namespace zx { namespace smartchase {

// [Doruk-Aksoy] How much longer a way may be to count as good: one step an eighth of a turn off the shortest.
const int kSlack = 4;

// [Doruk-Aksoy] What a monster sees on the map from where it stands.
struct Look
{
	const Group *group;
	Cells cells;		// on every layer that shows it there, all as far from the target
	Field field;
	bool straight;		// today's walk is open all the way to the target, and the field is not looked up then
	bool apart = false;	// no way at all leads there
	Way *way = NULL;	// one learnt from a player that it is at and that leads there sooner than the map from here
	int wayAt = 0;		// and the place on it
	int64_t x, y;		// sixteenths
	unsigned Dirs(int slack) const
	{
		unsigned dirs = 0;
		for (int k = 0; k < cells.count; k++)
			dirs |= field.Dirs(cells.at[k], slack);
		return dirs;
	}
	// [Doruk-Aksoy] The cell a direction leads out of.
	int CellFor(int dir) const
	{
		int k = 0;
		while (k < cells.count - 1 && !(field.Dirs(cells.at[k], kSlack) >> dir & 1))
			k++;
		return cells.at[k];
	}
};

// [Doruk-Aksoy] Whether the maps speak for this monster now: moving, on its feet and climbing and dropping as they assume unless it flies, and after a living player's own body.
bool MapsServe(AActor *actor);
// [Doruk-Aksoy] Looks the monster up, noting it as a user of its size's maps; false without a way to its target. A walker held to no eight directions goes straight by the line itself.
bool LookUp(AActor *actor, Look &look, bool anyAngle = false);

enum Outcome { kMoved, kByActor, kByWall };
// [Doruk-Aksoy] One step towards an offset in sixteenths, no longer than it or the walker's speed.
Outcome WalkTo(AActor *actor, int64_t dx, int64_t dy);

// [Doruk-Aksoy] Every way of the order was refused, each by that actor or NULL: whether it asked one of them to give way and waits for that.
bool MeetCrowd(AActor *actor, const Look &look, const DirOrder &order, AActor *const (&by)[8]);

}} // namespace zx::smartchase

#endif // ZX_SMARTCHASE_FOLLOW_H
