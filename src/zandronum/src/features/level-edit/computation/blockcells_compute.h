// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Which blockmap cells a line is in, and a blockmap whose cells' lists can be changed one by one.

#ifndef ZX_BLOCKCELLS_COMPUTE_H
#define ZX_BLOCKCELLS_COMPUTE_H

#include <vector>

namespace zx { namespace leveledit {

// [Doruk-Aksoy] A blockmap's corner in map units and its size in cells of 128.
struct BlockShape
{
	int x, y;
	int cols, rows;
	bool Holds(int atX, int atY) const;
};

// [Doruk-Aksoy] Every cell the walk of a line from (x1, y1) to (x2, y2) in map units passes, in the order P_CreateBlockMap always filled them.
std::vector<int> ComputeBlockCells(int x1, int y1, int x2, int y2, const BlockShape &shape);

// [Doruk-Aksoy] A blockmap lump in the engine's form, owned by whoever fills it: the shape, each cell's offset, then the lists, each from a 0 to a -1.
struct BlockLump
{
	int *data;
	int used, size;
	std::vector<int> room;   // [Doruk-Aksoy] by cell, how many entries its list has to itself; 0 for one it may share
};

// [Doruk-Aksoy] How many entries a lump has up to the end of its last list.
int ComputeBlockLumpSize(const int *data);

// [Doruk-Aksoy] A line and the cells it is in now, which it is to be in alone.
struct BlockMove
{
	int line;
	std::vector<int> cells;
};

// [Doruk-Aksoy] Puts lines into the cells they are in now and out of the rest of `cells`, which holds all they were or are in, each once; a lump with no room left is replaced by a larger one.
void ComputePatchedBlocks(BlockLump &lump, const std::vector<BlockMove> &moves, const std::vector<int> &cells);

}} // namespace zx::leveledit

#endif
