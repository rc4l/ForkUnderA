// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The level's nodes, subsectors, segs and vertices as a LocalTree, and what it changes written back into them.

#ifndef ZX_LEVELTREE_H
#define ZX_LEVELTREE_H

#include <vector>

#include "features/level-edit/computation/localtree_compute.h"
#include "features/level-patch/levelpatch.h"

namespace zx { namespace leveledit {

// [Doruk-Aksoy] How many vertices are the map's own, and how many slots theirs and those scripts add take, after which come the nodes'.
struct OwnVertices
{
	int loaded, room;
};

// [Doruk-Aksoy] Whether the level's arrays have spare entries for nodes made in play.
bool HasRoom();
OwnVertices VertexRoom();

// [Doruk-Aksoy] Copies the level's arrays into larger ones whose spare entries nothing reaches; `own` slots of the vertices are there already.
void MakeRoom(const OwnVertices &own);
void ForgetRoom();

// [Doruk-Aksoy] Reads the level's arrays into the tree, once their partners are known.
void TakeTree(const MapModel &model);

// [Doruk-Aksoy] Works out the tree for the lines that moved and what that changes, with the level's arrays left as they are; false when it takes the whole tree made again.
bool PatchTree(const MapModel &model, const std::vector<TreeMove> &moves, const std::vector<std::vector<int>> &groups, LevelPatch &patch);

// [Doruk-Aksoy] Writes what PatchTree changed into the level's arrays, and lists the sectors whose subsectors did.
void WriteTree(LevelPatch &patch);

// [Doruk-Aksoy] What is wrong with the level's own arrays, read afresh.
TreeFaults CheckTree(const MapModel &model);

}} // namespace zx::leveledit

#endif
