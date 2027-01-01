// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Where walkers go into a mouth and come out of its other one, from eight sides, and when its ways are looked at again.
#ifndef ZX_SMARTCHASE_PASSAGES_COMPUTE_H
#define ZX_SMARTCHASE_PASSAGES_COMPUTE_H

#include "features/smart-chase/computation/ways_compute.h"
#include "features/smart-chase/passages.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace zx { namespace smartchase {

const int kSides = 8;

// [Doruk-Aksoy] A pair in sixteenths.
struct Mouths
{
	int id;
	WayPoint at[2];
	int64_t radius;
};

// [Doruk-Aksoy] The first pairs of a list as the maps hold them, those with no id left out and no more than there is room for.
std::vector<Mouths> ComputeMouths(const std::vector<Passage> &passages);
// [Doruk-Aksoy] The pair of this number, or NULL.
const Mouths *ComputeMouthsOf(const std::vector<Mouths> &all, int id);

// [Doruk-Aksoy] The place this far from a mouth's centre on one of its sides, at the height of its lowest point.
WayPoint ComputeMouthSide(const Mouths &pair, int mouth, int side, int64_t away);
// [Doruk-Aksoy] The places from so far before a mouth's edge on one side to the first one well within it, a step apart, since its very edge is not in it.
std::vector<WayPoint> ComputeMouthApproach(const Mouths &pair, int mouth, int side, int64_t before, int64_t step);
// [Doruk-Aksoy] Whether a walker's middle is within a mouth, by the ground and by its height.
bool ComputeInMouth(const Mouths &pair, int mouth, const WayPoint &feet, int64_t tall);
// [Doruk-Aksoy] Where one within a mouth comes out: as far past the other one's edge as it came past this one's, on the opposite side, and by the side it was to come from when it stands in the very middle.
WayPoint ComputeMouthExit(const Mouths &pair, int mouth, int side, int64_t x, int64_t y);

// [Doruk-Aksoy] What became of the pairs since their ways were last looked at: nothing much, one moved a cell on, or one came, went or was put elsewhere.
enum MouthNews { kSameMouths, kMovedMouths, kOtherMouths };
MouthNews ComputeMouthNews(const std::vector<Mouths> &was, const std::vector<Mouths> &now);

// [Doruk-Aksoy] Moves the ways through these pairs with their mouths and drops those whose pair is gone; true when one was dropped.
bool ComputeWaysMoved(const std::vector<Mouths> &was, const std::vector<Mouths> &now, std::vector<Way> &ways);
// [Doruk-Aksoy] Puts the ways just found through the mouths in place of the ones before, each keeping what was known of its waits; false when the maps have nothing new to learn of it.
bool ComputeWaysTaken(std::vector<Way> &ways, std::vector<Way> found);

}} // namespace zx::smartchase

#endif // ZX_SMARTCHASE_PASSAGES_COMPUTE_H
