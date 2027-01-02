// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Ways the maps cannot know from the level's lines, learnt from where players walked: over bridges made of actors and through teleport lines.
#ifndef ZX_SMARTCHASE_WAYS_COMPUTE_H
#define ZX_SMARTCHASE_WAYS_COMPUTE_H

#include "features/smart-chase/computation/walklinks_compute.h"

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace zx { namespace smartchase {

// [Doruk-Aksoy] A place on the way, in sixteenths.
struct WayPoint { int64_t x, y, z; };

// [Doruk-Aksoy] Ways one size of walker learns at the most, and the pairs of mouths it goes through, by eight sides of each (passages_compute.h).
const int kMostWays = 32, kMostPassages = 8;

// [Doruk-Aksoy] Tics a landing spot stays taken before its way rests, how long the rest is, and a gap without a waiting walker that starts the count again.
const int kMostHeld = 5 * 35, kWayRest = 10 * 35, kHeldGap = 35;

// [Doruk-Aksoy] Since when walkers waited for a way's landing spot, when one last did, and until when the way rests.
struct Hold { int since, last, until; };

// [Doruk-Aksoy] Which side of which mouth of a pair a way leads into, id 0 for none.
struct Through { int id, mouth, side; };

struct Way
{
	int from, to;		// the cells at its ends, the last and the next one the maps know
	int line;			// the teleport line it leads through, or -1
	std::vector<WayPoint> path;
	WayPoint land;		// where the line sends to
	int wide, tall;		// the largest radius and height it was tried for, in map units
	int refused;		// how often a monster found a wall on it since one last got along
	Hold hold;
	Through through;	// its path ends in that mouth's middle, and land is where it comes out
};

// [Doruk-Aksoy] Notes a walker that found the landing spot taken or free, and says whether it waits there.
bool ComputeWaitsForLanding(Hold &hold, bool taken, int now);

// [Doruk-Aksoy] What walking a path from one of its points to the end costs, counted as the maps count, at least 1 and at most kMostJump.
int ComputeWayCost(const std::vector<WayPoint> &path, size_t at);
// [Doruk-Aksoy] The point of a path nearest to a walker within reach to each side and step up or down, or -1.
int ComputeWayPlace(const std::vector<WayPoint> &path, int64_t x, int64_t y, int64_t z, int64_t reach, int64_t step);
// [Doruk-Aksoy] The point a walker at one of them heads for: the first further on that is a stride away, never one behind it, where the next walker stands.
int ComputeWayNext(const std::vector<WayPoint> &path, int at, int64_t x, int64_t y, int64_t stride);
// [Doruk-Aksoy] Whether two walks of the maps' cells are the same but for a few cells at their ends.
bool ComputeSameEnds(const Grid &grid, int from, int to, int otherFrom, int otherTo);
// [Doruk-Aksoy] The jumps the ways are to a flood, with the cells and blocks they lead into marked.
void ComputeJumps(const Grid &grid, const Pockets &pockets, const std::vector<Way> &ways, Jumps &out);
// [Doruk-Aksoy] Adds every area some way leads from into one of these, each from its area to another's.
void ComputeFeeding(const std::vector<std::pair<int32_t, int32_t> > &ways, std::vector<int32_t> &areas);
// [Doruk-Aksoy] The points this far before and behind a line, seen from its front, where a walker at (x, y) crosses it, as far from the line's ends too when it is long enough.
std::pair<WayPoint, WayPoint> ComputeLineCrossing(const Wall &line, int64_t x, int64_t y, int64_t z, int64_t before, int64_t behind);

// [Doruk-Aksoy] Where one player walked lately, and for each size of walker the last place on it the maps know.
class Trail
{
public:
	struct Since
	{
		int cell = -1;			// -1 while none is known
		int64_t at = 0;			// that place's number on the trail
		bool off = false;		// whether the player stood on something the maps do not show since
	};
	Since since[kGroups];

	// [Doruk-Aksoy] Adds a place when it is far enough from the last one, and says so; one too far away to have been walked to starts the trail over.
	bool Note(const WayPoint &point);
	void Break();
	bool Empty() const { return points.empty(); }
	const WayPoint &Last() const { return points.back(); }
	// [Doruk-Aksoy] The player stands on a cell a size's maps know, with whether the maps link it to the last one: true when the walk between them is news, given in path.
	bool Arrive(int group, int cell, bool linked, std::vector<WayPoint> &path);
	// [Doruk-Aksoy] The walk since the last known place, or none when that was too long ago.
	bool PathSince(int group, std::vector<WayPoint> &path) const;

private:
	std::vector<WayPoint> points;
	int64_t first = 0;		// the number of points[0]
};

}} // namespace zx::smartchase

#endif // ZX_SMARTCHASE_WAYS_COMPUTE_H
