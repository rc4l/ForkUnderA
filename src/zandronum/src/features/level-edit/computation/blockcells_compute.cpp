// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/level-edit/computation/blockcells_compute.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <utility>

namespace zx { namespace leveledit {

namespace {

const int kBlockBits = 7;
const int kBlockSize = 1 << kBlockBits;
const int kHeader = 4;

int Scaled(int a, int b, int c)
{
	return int(int64_t(a) * b / c);
}

} // namespace

bool BlockShape::Holds(int atX, int atY) const
{
	return atX >= x && atY >= y && (atX - x) >> kBlockBits < cols && (atY - y) >> kBlockBits < rows;
}

std::vector<int> ComputeBlockCells(int x1, int y1, int x2, int y2, const BlockShape &shape)
{
	std::vector<int> cells;
	const int dx = x2 - x1, dy = y2 - y1;
	int bx = (x1 - shape.x) >> kBlockBits, by = (y1 - shape.y) >> kBlockBits;
	const int bx2 = (x2 - shape.x) >> kBlockBits, by2 = (y2 - shape.y) >> kBlockBits;
	int block = bx + by * shape.cols;
	const int last = bx2 + by2 * shape.cols;
	const int xchange = dx < 0 ? -1 : 1, ychange = dy < 0 ? -1 : 1, ymove = ychange * shape.cols;

	if (by == by2 || bx == bx2)
	{
		const int step = by == by2 ? 1 : shape.cols;
		for (int at = std::min(block, last); at <= std::max(block, last); at += step)
			cells.push_back(at);
		return cells;
	}
	int adx = std::abs(dx);
	const int ady = std::abs(dy);
	if (adx == ady)
	{
		int xb = (x1 - shape.x) & (kBlockSize - 1), yb = (y1 - shape.y) & (kBlockSize - 1);
		xb = dx < 0 ? kBlockSize - xb : xb;
		yb = dy < 0 ? kBlockSize - yb : yb;
		if (xb < yb)
			adx--;
	}
	if (adx >= ady)
	{
		const int yadd = dy < 0 ? -1 : kBlockSize;
		do
		{
			const int stop = (Scaled((by << kBlockBits) + yadd - (y1 - shape.y), dx, dy) + (x1 - shape.x)) >> kBlockBits;
			while (bx != stop)
			{
				cells.push_back(block);
				block += xchange;
				bx += xchange;
			}
			cells.push_back(block);
			block += ymove;
			by += ychange;
		} while (by != by2);
		for (; block != last; block += xchange)
			cells.push_back(block);
	}
	else
	{
		const int xadd = dx < 0 ? -1 : kBlockSize;
		do
		{
			const int stop = (Scaled((bx << kBlockBits) + xadd - (x1 - shape.x), dy, dx) + (y1 - shape.y)) >> kBlockBits;
			while (by != stop)
			{
				cells.push_back(block);
				block += ymove;
				by += ychange;
			}
			cells.push_back(block);
			block += xchange;
			bx += xchange;
		} while (bx != bx2);
		for (; block != last; block += ymove)
			cells.push_back(block);
	}
	cells.push_back(block);
	return cells;
}

int ComputeBlockLumpSize(const int *data)
{
	const int cells = data[2] * data[3];
	int size = kHeader + cells;
	for (int cell = 0; cell < cells; cell++)
	{
		int at = data[kHeader + cell];
		while (data[at] != -1)
			at++;
		size = std::max(size, at + 1);
	}
	return size;
}

void ComputePatchedBlocks(BlockLump &lump, const std::vector<BlockMove> &moves, const std::vector<int> &cells)
{
	lump.room.resize(size_t(lump.data[2]) * lump.data[3], 0);
	std::vector<int> moved;
	std::vector<std::pair<int, int>> added;
	for (const BlockMove &m : moves)
	{
		moved.push_back(m.line);
		for (int cell : m.cells)
			added.push_back(std::make_pair(cell, m.line));
	}
	std::sort(moved.begin(), moved.end());
	std::sort(added.begin(), added.end());
	std::vector<int> was, now;
	for (int cell : cells)
	{
		was.clear();
		now.clear();
		const int offset = lump.data[kHeader + cell];
		for (const int *line = lump.data + offset + 1; *line != -1; line++)
		{
			was.push_back(*line);
			if (!std::binary_search(moved.begin(), moved.end(), *line))
				now.push_back(*line);
		}
		for (auto at = std::lower_bound(added.begin(), added.end(), std::make_pair(cell, -1)); at != added.end() && at->first == cell; ++at)
			now.push_back(at->second);
		std::sort(now.begin(), now.end());
		now.erase(std::unique(now.begin(), now.end()), now.end());
		if (now == was)
			continue;
		const int wants = int(now.size()) + 2;
		if (wants > lump.room[cell])
		{
			const int room = wants + wants / 2 + 2;
			if (lump.used + room > lump.size)
			{
				lump.size = (lump.used + room) * 2;
				int *const larger = new int[lump.size];
				std::copy(lump.data, lump.data + lump.used, larger);
				delete[] lump.data;
				lump.data = larger;
			}
			lump.data[kHeader + cell] = lump.used;
			lump.room[cell] = room;
			lump.used += room;
		}
		int *at = lump.data + lump.data[kHeader + cell];
		*at++ = 0;
		at = std::copy(now.begin(), now.end(), at);
		*at = -1;
	}
}

}} // namespace zx::leveledit
