// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Places above one another: the stories a sector's 3D floors make, the layers of the grid that hold them, and the two stops of a lift.
#ifndef ZX_SMARTCHASE_STORIES_COMPUTE_H
#define ZX_SMARTCHASE_STORIES_COMPUTE_H

#include <cstdint>
#include <vector>

#include "features/smart-chase/computation/walklinks_compute.h"

namespace zx { namespace smartchase {

// [Doruk-Aksoy] Layers a level gets at the most, the first one its own floors.
const int kMaxLayers = 4;

// [Doruk-Aksoy] A solid 3D floor at one place, raw 16.16; there is false while it does not exist.
struct Slab { int64_t bottom, top; bool there; };
struct Story { int64_t floor, ceiling; };

// [Doruk-Aksoy] Where a walker stands on a sector's story, 0 for its own floor and k for its kth slab's top, with the lowest thing over it; no headroom at all where the story is not to be stood on.
Story ComputeStory(int64_t floor, int64_t ceiling, const std::vector<Slab> &slabs, int story);
// [Doruk-Aksoy] The story feet at z stand on, or fall to.
int ComputeStoryAt(int64_t z, const std::vector<Slab> &slabs);

// [Doruk-Aksoy] Two sectors' stories a walker can step between.
struct StoryStep { int sectorA, storyA, sectorB, storyB; };
// [Doruk-Aksoy] Which story each layer shows of each sector: the first shows every floor, and the others hold the slabs so that as many steps as fit have both ends on one layer, showing the floors elsewhere.
void ComputeLayers(const std::vector<int> &slabs, const std::vector<StoryStep> &steps, int most, std::vector<std::vector<uint8_t> > &layers);

// [Doruk-Aksoy] Gives the grid its layers, given each cell's sector and the cells that differ from the first layer's (by layer from the second on): only what is near those is read there, and cells showing one place are joined.
void ComputeLayeredGrid(const std::vector<int> &sectorOf, const std::vector<std::vector<uint8_t> > &layers, const std::vector<std::vector<uint8_t> > &differs, Grid &grid);

// [Doruk-Aksoy] The stop of a running lift that a floor beside it lies nearest to.
int64_t ComputeStop(int64_t low, int64_t high, int64_t beside);

// [Doruk-Aksoy] A two-sided polyobject line's sides, still those of the room it was drawn in, made those of a walker crossing it here: Doom takes the higher floor and the lower ceiling of all three.
void ComputeOver(const Story &here, Story &front, Story &back);

}} // namespace zx::smartchase

#endif // ZX_SMARTCHASE_STORIES_COMPUTE_H
