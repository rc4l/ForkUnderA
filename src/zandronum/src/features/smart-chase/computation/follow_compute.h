// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] How a monster follows a flow map: whether it may, the directions to try in turn, how long to keep one, and the bent step that lines it up with a narrow gap.
#ifndef ZX_SMARTCHASE_FOLLOW_COMPUTE_H
#define ZX_SMARTCHASE_FOLLOW_COMPUTE_H

#include "features/smart-chase/computation/walklinks_compute.h"

#include <cstddef>
#include <cstdint>

namespace zx { namespace smartchase {

// [Doruk-Aksoy] Whether a monster follows maps under sv_fua_smartchase: 0 nobody, 1 those with +FUA_SMARTCHASE, 2 all but +FUA_NOSMARTCHASE.
bool ComputeFollows(int setting, bool smart, bool notSmart);

// [Doruk-Aksoy] A walker's route byte: 0 for none, 1 to 127 for the chase calls to its next look at the map with that one, past 128 the re-plans it still leaves the map alone, and past 192 what had opened when it last found that no way leads to its target.
const int kLegMost = 127, kApart = 192;
bool ComputeOnLeg(uint8_t route);
// [Doruk-Aksoy] Counts one chase call of a leg and says whether it ends here, where the walker looks at the map again.
bool ComputeLegEnds(uint8_t &route);
uint8_t ComputeRouteDropped(int replans);
uint8_t ComputeRouteApart(unsigned openings, int player);
bool ComputeIsApart(uint8_t route);
// [Doruk-Aksoy] Counts one re-plan of a dropped route and says whether the walker still leaves the map alone.
bool ComputeRouteStaysDropped(uint8_t &route);

// [Doruk-Aksoy] The areas a player was in lately, as one beside a wall may stand for either side's in turn.
struct SeenAreas
{
	static const int kSeen = 4;
	int32_t area[kSeen] = {};
	int tic[kSeen] = {};
	// [Doruk-Aksoy] Notes it in one and says whether it was not in it for keep tics.
	bool Enter(int32_t to, int now, int keep);
};

// [Doruk-Aksoy] Whether the walk today's chase would take between two cells, slantwise and then straight, is open all the way within most cells.
bool ComputeStraightClear(const Grid &grid, const Links &links, int from, int to, int most);

struct DirOrder
{
	int count = 0;
	uint8_t dirs[8] = {};
};
// [Doruk-Aksoy] The directions that get closer in the order to try them: today's own picks towards an offset (raw 16.16) first where the map agrees, then the shortest ways from a random one on, then the rest, and turning right round last.
// [Doruk-Aksoy] best holds the shortest ways and good those a little longer too; olddir is 8 for none, and roll is any random number.
DirOrder ComputeDirOrder(unsigned best, unsigned good, int64_t dx, int64_t dy, int olddir, uint32_t roll);

// [Doruk-Aksoy] How far off a partly free edge's crossing point a walker may be and still walk straight at it.
const int kLinedUp = kUnit / 4;
// [Doruk-Aksoy] Whether a walker at (x, y) can walk one way out of a cell without lining up first.
bool ComputeRunsOn(const Grid &grid, const Links &links, int cell, int dir, int64_t x, int64_t y);

// [Doruk-Aksoy] How many cells on in one direction the map still leads that way, by the distance dist gives for a cell; pockets span two cells, so one step without a gain is allowed.
template <class D> int ComputeRun(const Grid &grid, const Links &links, int cell, int dir, int64_t x, int64_t y, int most, D dist)
{
	int run = 0;
	bool level = false;
	for (int here = dist(cell); run < most && ComputeRunsOn(grid, links, cell, dir, x, y); run++)
	{
		cell += kDirY[dir] * grid.w + kDirX[dir];
		const int there = dist(cell);
		if (there > here || (there == here && level))
			break;
		level = there == here;
		here = there;
	}
	return run;
}

// [Doruk-Aksoy] Chase calls until a walker at (x, y) in the cell, this far a call, has entered the cell run cells on; 1 at the least and kLegMost at the most.
int ComputeLegCalls(const Grid &grid, int cell, int dir, int run, int64_t x, int64_t y, int64_t step);

// [Doruk-Aksoy] A step towards an offset, all raw 16.16: the whole offset when it is no longer than most, else most long.
void ComputeStepToward(int64_t dx, int64_t dy, int64_t most, int64_t &outx, int64_t &outy);

}} // namespace zx::smartchase

#endif // ZX_SMARTCHASE_FOLLOW_COMPUTE_H
