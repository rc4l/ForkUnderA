// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] What a monster on a route does about the others in its way: how long it has been stuck, whether a wait still holds, who goes first, and where the other steps to.
#ifndef ZX_SMARTCHASE_CROWD_COMPUTE_H
#define ZX_SMARTCHASE_CROWD_COMPUTE_H

#include "features/smart-chase/computation/flood_compute.h"

#include <cstdint>

namespace zx { namespace smartchase {

// [Doruk-Aksoy] The spot a walker has kept near, in sixteenths, and the tics of chasing it spent there.
struct Anchor
{
	int64_t x = 0, y = 0;
	int tic = -1, stuck = 0;
};
// [Doruk-Aksoy] Counts one chase call at (x, y); false once the walker is a cell away from the spot, which then moves to it.
bool ComputeStaysNear(Anchor &anchor, int64_t x, int64_t y, int tic);

// [Doruk-Aksoy] What a waiting walker saw when its wait began, raw 16.16, any change of which ends the wait.
struct Sight
{
	int64_t x, y;			// its own place
	uint64_t ahead;			// a mix of where those in its way stand
	const void *target;
	int health;
	unsigned dirs;			// the ways the map gave
	bool close;				// its target is near
};
// [Doruk-Aksoy] Whether a wait goes on: nothing it saw changed, but for health won and ways lost, and its time is not up.
bool ComputeStillWaits(const Sight &was, const Sight &now, int tic, int until);

// [Doruk-Aksoy] Whether two boxes stand within a gap of each other, by the offset between their middles and their radii.
bool ComputeBeside(int64_t dx, int64_t dy, int64_t radii, int64_t gap);

// [Doruk-Aksoy] Mixes one more monster's place into what a walker saw ahead of it, so that any of them moving shows.
uint64_t ComputeSeen(uint64_t seen, int64_t x, int64_t y);

// [Doruk-Aksoy] Which of two walkers in each other's way goes first: the nearer by the map, else the one that needs the shorter step to get on, else the one with the lower number, so both always agree.
struct Claim
{
	int here;			// the map's distance
	int64_t off;		// how far the place it wants is
	int number;
};
bool ComputeGoesFirst(const Claim &mine, const Claim &other);

// [Doruk-Aksoy] How a walker clears the place another wants: the ways along the axes in the order to try them, shortest first, and how far each must take it.
struct Shift
{
	int count = 0;
	uint8_t dirs[4] = {};
	int64_t far[4] = {};
};
// [Doruk-Aksoy] (dx, dy) is the offset from the wanted place to the walker, radii their radii together, and open the directions no wall shuts.
Shift ComputeShift(int64_t dx, int64_t dy, int64_t radii, unsigned open);

// [Doruk-Aksoy] How far a walker can go one way along an axis before it touches another whose offset from it is (dx, dy); 0 when they touch or that one is not that way.
int64_t ComputeRoomTo(int dir, int64_t dx, int64_t dy, int64_t radii);

}} // namespace zx::smartchase

#endif // ZX_SMARTCHASE_CROWD_COMPUTE_H
