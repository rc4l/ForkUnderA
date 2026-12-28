// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Where a walker of one size can step on a level: 32-unit cells linked through the free part of the edges between them, pockets of linked cells for a coarser map, and the areas they join into.
#ifndef ZX_SMARTCHASE_WALKLINKS_COMPUTE_H
#define ZX_SMARTCHASE_WALKLINKS_COMPUTE_H

#include <cstdint>
#include <vector>

namespace zx { namespace smartchase {

// [Doruk-Aksoy] Lengths here are sixteenths of a map unit, so every product stays exact in 64 bits.
const int kUnit = 16;
const int kCell = 32 * kUnit;

// [Doruk-Aksoy] The eight directions in dirtype_t's order, east first and turning left; odd ones are diagonal.
const int kDirX[8] = { 1, 1, 0, -1, -1, -1, 0, 1 };
const int kDirY[8] = { 0, 1, 1, 1, 0, -1, -1, -1 };

// [Doruk-Aksoy] Cells in rows from the south-west, a level with places above one another having its layers one after the other (stories_compute.h).
struct Grid
{
	int32_t x0 = 0, y0 = 0;
	int w = 0, h = 0, layers = 1;
	std::vector<uint8_t> active;	// with more layers than one, the cells read on each
	std::vector<int32_t> twins;		// and the next cell that shows the same place, in a ring
	std::vector<uint8_t> joined;	// whether any cell of a two by two block has one
	std::vector<uint8_t> waits;		// while lifts run, the cells on them
	int PerLayer() const { return w * h; }
	int Rows() const { return h * layers; }
	int Cells() const { return w * h * layers; }
	int LayerOf(int cell) const { return layers == 1 ? 0 : cell / (w * h); }
	int RowOf(int cell) const { return layers == 1 ? cell / w : cell / w % h; }
};

struct Wall { int32_t ax, ay, bx, by; };

// [Doruk-Aksoy] A box in sixteenths, empty at first.
struct Area
{
	int64_t minX = INT64_MAX, minY = INT64_MAX, maxX = INT64_MIN, maxY = INT64_MIN;
	void Grow(const Area &other);
	Area Wider(int64_t by) const { return Area{ minX - by, minY - by, maxX + by, maxY + by }; }
	bool Meets(const Area &other) const { return minX <= other.maxX && other.minX <= maxX && minY <= other.maxY && other.minY <= maxY; }
};
// [Doruk-Aksoy] Adds a box to some that lie apart, as one with every one it meets, so they lie apart after it too.
void ComputeAreaAdded(std::vector<Area> &areas, Area area);
// [Doruk-Aksoy] Whether a box lies on the grid.
bool ComputeOnGrid(const Grid &grid, const Area &area);

// [Doruk-Aksoy] Cells i0..i1 by j0..j1, both ends included.
struct Rect { int i0, j0, i1, j1; };

// [Doruk-Aksoy] Whether P_TestActivateLine lets a monster use a door line: one for monsters alone always, and one players use too only when flagged for monsters or by the old rules for slow doors.
bool ComputeMonsterUses(bool playerUse, bool monsterUse, bool flagged, bool oldRules);

// [Doruk-Aksoy] What decides whether a line stops a walker, its heights raw 16.16.
struct LineFacts
{
	bool twoSided = false;
	bool blocks = false;		// its flags stop this walker
	bool teleports = false;		// a monster crossing it is sent elsewhere
	bool steep = false;			// a floor beside it slopes more than this walker gets over
	int64_t floorFront = 0, floorBack = 0, ceilingFront = 0, ceilingBack = 0;
	bool bar = false;			// a solid middle texture, crossed under or over
	int64_t barLow = 0, barHigh = 0;
};

// [Doruk-Aksoy] An edge between two cells: shut, whole, or free in part with where its middle lies.
const uint8_t kEdgeShut = 254;
const uint8_t kEdgeWhole = 255;

// [Doruk-Aksoy] A way the lines do not show, from one cell to another, as ways_compute.h learns them, and what walking it costs.
struct Jump { int to, from, cost; };
const int kMostJump = 250;
// [Doruk-Aksoy] All of them, with the cells they lead to and those cells' blocks marked; every list empty without any.
struct Jumps
{
	std::vector<Jump> list;
	std::vector<uint8_t> cells, blocks;
};

struct Links
{
	std::vector<uint8_t> dirs;			// a bit for each direction a walker can step from the cell
	std::vector<uint8_t> east, north;	// the cell's east and north edges
	Jumps jumps;						// which only the floods follow
};

// [Doruk-Aksoy] Blocks of two by two cells, each split into up to four pockets of cells linked inside it.
struct Pockets
{
	int w = 0, h = 0;
	std::vector<uint8_t> of;		// each cell's pocket in its block
	std::vector<uint32_t> links;	// block * 4 + pocket: four bits a direction, one for each pocket of the block there it leads to
};

// [Doruk-Aksoy] A grid over the box with a cell to spare on every side and an even number of rows, or an empty one past maxCells.
Grid ComputeGrid(int64_t minX, int64_t minY, int64_t maxX, int64_t maxY, int64_t maxCells);
// [Doruk-Aksoy] The cell holding a point, or -1 outside the grid.
int ComputeCellAt(const Grid &grid, int64_t x, int64_t y);
// [Doruk-Aksoy] The cells a box touches, clipped to the grid; false when it misses it.
bool ComputeCellRect(const Grid &grid, int64_t minX, int64_t minY, int64_t maxX, int64_t maxY, Rect &out);

// [Doruk-Aksoy] The monsters one map serves: every one at most this wide and tall, in map units, whether they fly, and whether one is first looked at for being penned in, as mappers do with bosses.
struct SizeGroup { int radius, height; bool flies, boss; };
// [Doruk-Aksoy] A radius of 32 would close Doom's 64-wide doors, which a Demon's 30 fits, and one of 48 the 96-wide halls a Cyberdemon's 40 fits.
const SizeGroup kSizeGroups[] = { { 31, 64, false, false }, { 48, 64, false, false }, { 64, 64, false, false }, { 47, 110, false, true }, { 128, 110, false, true }, { 31, 64, true, false } };
const int kGroups = 6;
// [Doruk-Aksoy] The first group a monster fits, or -1, its sizes raw 16.16.
int ComputeSizeGroup(int64_t radius, int64_t height, bool flies);

// [Doruk-Aksoy] Whether a ramp stops a walker at its ends: its box meets the end while its middle, whose floor it stands on, is still its radius away and a step or more off in height.
// [Doruk-Aksoy] The floor's plane by its normal, the radius in map units, and how far the ramp rises and the step raw 16.16, as a ramp that rises no more than a step stops nobody.
bool ComputeRampStops(int64_t a, int64_t b, int64_t c, int radius, int64_t rise, int64_t step);
// [Doruk-Aksoy] Whether a walker this tall that climbs and drops at most step cannot cross the line, all raw 16.16.
bool ComputeLineIsWall(const LineFacts &line, int64_t height, int64_t step);
// [Doruk-Aksoy] A flyer's step, more than any two floors are apart.
const int64_t kAnyStep = INT64_MAX;

// [Doruk-Aksoy] Where along x = at (y = at when swapped) a box of this half-width centred there would touch the wall, or false when nowhere.
bool ComputeWallSpan(const Wall &wall, int64_t at, int64_t radius, bool swapped, int64_t &lo, int64_t &hi);

// [Doruk-Aksoy] A line that stops nobody alone but may with another: for a walker its lower and its higher floor, for a flyer its lower ceiling and its higher floor.
struct StepLine { Wall line; int32_t low, high; };
// [Doruk-Aksoy] Those two in sixteenths, or false for a line that is the same on both sides.
bool ComputeStep(const LineFacts &line, bool flies, int32_t &low, int32_t &high);
// [Doruk-Aksoy] How far the higher may lie over the lower: a walker's step, or for a flyer its own height under it.
int32_t ComputeStepSpan(const SizeGroup &size);
// [Doruk-Aksoy] Two step lines a walker cannot stand across together, and how far each reaches, a little past the walker's radius where the band they share is thinner than a cell and could pass between two edges.
struct StepPair { Wall a, b; int radius; };

// [Doruk-Aksoy] How far apart two lines are along the farther axis, as boxes measure.
int64_t ComputeBoxDistance(const Wall &a, const Wall &b);
// [Doruk-Aksoy] The step lines close enough for one box of this radius that together span more than ComputeStepSpan, since Doom refuses a monster a place where its box covers both.
void ComputeStepPairs(const std::vector<StepLine> &lines, int radius, int32_t span, std::vector<StepPair> &out);

// [Doruk-Aksoy] Reads the rect's edges and links on one layer again; walls and pairs hold every one within radius + 2 * kCell of it.
void ComputeLinks(const Grid &grid, const std::vector<Wall> &walls, const std::vector<StepPair> &pairs, int radius, const Rect &rect, Links &links, int layer = 0);
// [Doruk-Aksoy] The middle of an edge's free part, in sixteenths from its start.
int ComputeEdgeCrossing(uint8_t edge);

// [Doruk-Aksoy] The edge a straight step out of a cell crosses, and a whole one for a slant step, which only whole edges allow.
uint8_t ComputeEdgeOf(const Grid &grid, const Links &links, int cell, int dir);
// [Doruk-Aksoy] Where a step out of a cell crosses its edge or corner: a shut or partly free edge's stored place, or a whole edge's nearest to where the walker is.
void ComputeExitPoint(const Grid &grid, const Links &links, int cell, int dir, int64_t x, int64_t y, int64_t &outx, int64_t &outy);
// [Doruk-Aksoy] The cell a walker stands for: its own, or when nothing leads out of that, as at a wall where its size group does not fit, the one with the nearest way out in the first ring of cells round it that has any.
// [Doruk-Aksoy] Only a way out nearer than reach counts, the walker's and the group's radius together, since both keep their radius from a wall between them; -1 when none is.
int ComputeStandingCell(const Grid &grid, const Links &links, int64_t x, int64_t y, int64_t reach, int layer = 0);
// [Doruk-Aksoy] Whether a walker is shut in: every cell it can reach from this one, fewer than most, lies short of the grid's edge; out is the rect they take.
bool ComputePenned(const Grid &grid, const Links &links, int cell, int most, Rect &out);
// [Doruk-Aksoy] Whether the links allow a step to a cell beside this one, straight there or round the corner.
bool ComputeStepLinked(const Grid &grid, const Links &links, int from, int to);

// [Doruk-Aksoy] Groups the rect's cells into pockets again, with the links of every block beside them; whether any of those links changed.
bool ComputePockets(const Grid &grid, const Links &links, const Rect &rect, Pockets &pockets, int layer = 0);
inline int ComputePocketNode(const Grid &grid, const Pockets &pockets, int cell)
{
	return ((cell / grid.w >> 1) * pockets.w + (cell % grid.w >> 1)) * 4 + pockets.of[cell];
}

}} // namespace zx::smartchase

#endif // ZX_SMARTCHASE_WALKLINKS_COMPUTE_H
