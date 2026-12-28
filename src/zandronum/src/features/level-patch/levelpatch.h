// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] What one change of the level's geometry touched, for whatever keeps something by node, subsector, seg, vertex, line or sector.

#ifndef ZX_LEVELPATCH_H
#define ZX_LEVELPATCH_H

#include <vector>

namespace zx { namespace leveledit {

// [Doruk-Aksoy] A part of the BSP tree made anew: its first node, or ~ its subsector, the node above that times two plus which child it is, and what the old one was made of, whose numbers the new one may have now.
struct TreePart
{
	int root;
	int up;
	int round;   // [Doruk-Aksoy] those of one round lie apart, though one may have the numbers another gave up; a later round's may stand on an earlier one's
	std::vector<int> nodes, leaves;
	std::vector<int> keptNodes = {}, keptLeaves = {};   // [Doruk-Aksoy] of the old ones, those that only moved and are under the new one too
};

// [Doruk-Aksoy] A subtree inside something that moved whole: its nodes, subsectors and segs are what they were, and only its vertices, partitions and boxes went along.
struct TreeCore
{
	std::vector<int> nodes, leaves;
	bool turned;   // [Doruk-Aksoy] whether it turned as well
};

// [Doruk-Aksoy] A vertex and every line that ends there now, none for one that was removed.
struct PatchCorner
{
	int vertex;
	std::vector<int> lines;
};

// [Doruk-Aksoy] A sector and a map section a subsector of it was in, before the change.
struct PatchSection
{
	int sector, section;
};

// [Doruk-Aksoy] Indexes into the engine's arrays, each once in every list; an entry that is spare now is listed too.
struct LevelPatch
{
	std::vector<int> nodes, subsectors, segs, vertices;
	std::vector<TreePart> parts;     // [Doruk-Aksoy] in the order they were made, each on top of those before it
	std::vector<TreeCore> cores;     // [Doruk-Aksoy] whose subsectors and segs are in the lists above only where they changed
	std::vector<int> carried;        // [Doruk-Aksoy] the subsectors of those that only went along, unless something after the tree changed one too
	std::vector<int> lines;          // [Doruk-Aksoy] those that moved, are new or were removed
	std::vector<int> sectors;        // [Doruk-Aksoy] those with such a line or with a subsector that changed, before or after
	std::vector<int> madeSectors;    // [Doruk-Aksoy] those that are new
	std::vector<int> floorSectors;   // [Doruk-Aksoy] those that a 3D floor came to or went from
	std::vector<PatchCorner> corners;   // [Doruk-Aksoy] vertices that lines came to or left
	std::vector<PatchSection> sections;   // [Doruk-Aksoy] of the subsectors that changed
	std::vector<int> sides;          // [Doruk-Aksoy] those whose segs changed, filled in as the renderer's level data is patched
};

}} // namespace zx::leveledit

#endif
