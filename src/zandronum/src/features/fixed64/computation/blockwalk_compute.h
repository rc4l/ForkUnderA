// [Doruk-Aksoy] Where a trace's walk through the blockmap starts, ends and steps, for FPathTraverse and P_SightPathTraverse, whose own copies of this math had one cut the trace's end to 32 bits.
//
// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
#ifndef ZX_BLOCKWALK_COMPUTE_H
#define ZX_BLOCKWALK_COMPUTE_H

#include <cstdint>

#include "computation/fixedmath.h"

namespace zx
{

// [Doruk-Aksoy] Raw 16.16 units to a block (128 map units), and to a sixteen-bit fraction of one.
const int kBlockWalkShift = 23, kBlockWalkFracShift = 7;

// [Doruk-Aksoy] The first and last blocks, the way each axis steps, and where the trace next crosses a column (yintercept) and a row (xintercept), in 16.16 blocks.
struct BlockWalk
{
	int mapx, mapy, endx, endy, stepx, stepy;
	int64_t xintercept, yintercept, xstep, ystep;
};

// [Doruk-Aksoy] One axis: the way it steps, how much of the first block is left that way, and the other axis's travel for each block of it.
inline void ComputeBlockWalkAxis(int64_t from, int64_t to, int fromBlock, int toBlock, int64_t otherTravel, int &step, int64_t &partial, int64_t &otherStep)
{
	const int64_t one = 65536;
	step = toBlock > fromBlock ? 1 : toBlock < fromBlock ? -1 : 0;
	partial = one;
	otherStep = 256 * one;
	if (step == 0) return;
	const int64_t inBlock = (from >> kBlockWalkFracShift) & (one - 1);
	partial = step > 0 ? one - inBlock : inBlock;
	otherStep = DivScale16(otherTravel, step > 0 ? to - from : from - to);
}

// [Doruk-Aksoy] The walk from (x1, y1) to (x2, y2), raw fixed and measured from the blockmap's origin, at full width since both a 32768-unit map and a shot past its edge exceed 32 bits.
inline BlockWalk ComputeBlockWalk(int64_t x1, int64_t y1, int64_t x2, int64_t y2)
{
	BlockWalk w;
	w.mapx = int(x1 >> kBlockWalkShift);
	w.mapy = int(y1 >> kBlockWalkShift);
	w.endx = int(x2 >> kBlockWalkShift);
	w.endy = int(y2 >> kBlockWalkShift);
	int64_t partialx, partialy;
	ComputeBlockWalkAxis(x1, x2, w.mapx, w.endx, y2 - y1, w.stepx, partialx, w.ystep);
	ComputeBlockWalkAxis(y1, y2, w.mapy, w.endy, x2 - x1, w.stepy, partialy, w.xstep);
	w.yintercept = (y1 >> kBlockWalkFracShift) + FixedMul(partialx, w.ystep);
	w.xintercept = (x1 >> kBlockWalkFracShift) + FixedMul(partialy, w.xstep);

	// [RH] Fix for traces that pass only through blockmap corners. In that case,
	// xintercept and yintercept can both be set ahead of mapx and mapy, so the
	// for loop would never advance anywhere.
	const int64_t one = 65536;
	if ((w.xstep == one || w.xstep == -one) && (w.ystep == one || w.ystep == -one))
	{
		if (w.ystep < 0) partialx = one - partialx;
		if (w.xstep < 0) partialy = one - partialy;
		if (partialx == partialy)
		{
			w.xintercept = int64_t(w.mapx) * one;
			w.yintercept = int64_t(w.mapy) * one;
		}
	}
	return w;
}

} // namespace zx

#endif // ZX_BLOCKWALK_COMPUTE_H
