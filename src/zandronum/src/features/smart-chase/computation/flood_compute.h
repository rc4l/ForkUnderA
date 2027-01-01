// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] A flow map: distances spread outward from the players over a level's walkable cells, a set number of cells at a time, and the directions that lead closer.
#ifndef ZX_SMARTCHASE_FLOOD_COMPUTE_H
#define ZX_SMARTCHASE_FLOOD_COMPUTE_H

#include "features/smart-chase/computation/walklinks_compute.h"

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace zx { namespace smartchase {

// [Doruk-Aksoy] A step's cost by direction, 5 straight and 7 diagonal; a pocket's block is two cells wide, so its steps count twice.
const int kStraight = 5, kDiagonal = 7;
const uint16_t kUnreached = 65535;

// [Doruk-Aksoy] What stepping onto a running lift or off it costs more, for the wait: half a ride's time in a walker's steps.
const int kLiftWait = 25;

// [Doruk-Aksoy] The ways worth going on from an open cell for each set of ways it was reached by, a bit each: straight on, and for a slant one the two beside it too, since another cell reaches the rest as soon.
struct Onward
{
	uint8_t ways[256], lowest[256];
	Onward();
};
extern const Onward kOnward;

// [Doruk-Aksoy] The whole level by pockets.
struct PocketGraph
{
	static const bool kKeepsWays = false;
	const Grid &grid;
	const Pockets &pockets;
	const Jumps *jumps;		// NULL without any, or for who asks what the lines alone link
	bool plain;		// one layer and no lift running
	PocketGraph(const Grid &g, const Pockets &p, const Jumps *j = nullptr) : grid(g), pockets(p), jumps(j != nullptr && !j->list.empty() ? j : nullptr), plain(g.twins.empty() && g.waits.empty()) {}
	int Size() const { return (int)pockets.links.size(); }
	// [Doruk-Aksoy] Every cell of a pocket.
	template <class F> void EachCell(int node, F take) const
	{
		const int corner = (node >> 2) / pockets.w * 2 * grid.w + (node >> 2) % pockets.w * 2;
		for (int k = 0; k < 4; k++)
		{
			const int cell = corner + (k & 1) + (k >> 1) * grid.w;
			if ((corner % grid.w) + (k & 1) < grid.w && cell < grid.Cells() && pockets.of[(size_t)cell] == (node & 3))
				take(cell);
		}
	}
	bool Waits(int node) const
	{
		bool any = false;
		if (!grid.waits.empty())
			EachCell(node, [&](int cell) { any |= grid.waits[(size_t)cell] != 0; });
		return any;
	}
	int WaitBetween(int from, int to) const { return Waits(from) != Waits(to) ? kLiftWait : 0; }
	template <class F> void Each(int node, F reach) const
	{
		uint32_t links = pockets.links[(size_t)node];
		for (int d = 0; links != 0; d++, links >>= 4)
		{
			unsigned to = links & 15u;
			for (int p = ((node >> 2) + kDirY[d] * pockets.w + kDirX[d]) * 4; to != 0; p++, to >>= 1)
				if (to & 1)
					reach(p, ((d & 1) ? 2 * kDiagonal : 2 * kStraight) + (plain ? 0 : WaitBetween(node, p)));
		}
		if (!grid.joined.empty() && grid.joined[(size_t)(node >> 2)])
			EachCell(node, [&](int cell) {
				for (int twin = grid.twins[(size_t)cell]; twin != cell; twin = grid.twins[(size_t)twin])
					reach(ComputePocketNode(grid, pockets, twin), 0);
			});
		if (jumps != nullptr && jumps->blocks[(size_t)(node >> 2)])
			for (const Jump &jump : jumps->list)
				if (ComputePocketNode(grid, pockets, jump.to) == node)
					reach(ComputePocketNode(grid, pockets, jump.from), jump.cost);
	}
	template <class F> void Each(int node, unsigned, F reach) const { Each(node, [&reach](int to, int cost) { reach(to, cost, 0u); }); }
};

// [Doruk-Aksoy] The cells within reach of a middle one, numbered from the window's corner in rows of a power of two.
struct CellWindow
{
	static const bool kKeepsWays = true;
	const Grid &grid;
	const Links &links;
	Rect rect;
	int w, h, shift;
	int middle;
	int first;		// the grid cell of its corner on the lowest layer
	int ahead[8];	// from a node to the next one each way
	bool plain;		// one layer and no lift running, so every step costs the same wherever it is
	const Jumps *jumps;		// NULL without any
	CellWindow(const Grid &g, const Links &l, int middle, int reach);
	// [Doruk-Aksoy] The window on every layer, one after the other.
	int Size() const { return (h << shift) * grid.layers; }
	// [Doruk-Aksoy] A grid cell's number in the window, or -1 outside it.
	int NodeOf(int cell) const;
	int WaitBetween(int from, int to) const { return !grid.waits.empty() && grid.waits[(size_t)from] != grid.waits[(size_t)to] ? kLiftWait : 0; }
	// [Doruk-Aksoy] Every step from a node that was reached by these ways, a bit each, with the bit of its own way.
	template <class F> void Each(int node, unsigned by, F reach) const
	{
		const int layer = grid.layers == 1 ? 0 : node / (h << shift), inLayer = node - layer * (h << shift);
		const int i = inLayer & ((1 << shift) - 1), j = inLayer >> shift;
		const int cell = layer * grid.PerLayer() + first + j * grid.w + i;
		unsigned dirs = links.dirs[(size_t)cell];
		// [Doruk-Aksoy] The directions that leave the window at its edges, by their bits.
		if (i == 0) dirs &= ~0x38u;
		if (i == w - 1) dirs &= ~0x83u;
		if (j == 0) dirs &= ~0xE0u;
		if (j == h - 1) dirs &= ~0x0Eu;
		// [Doruk-Aksoy] All eight ways out open means every corner round the cell is, and so the ways past it.
		if (dirs == 0xffu && plain)
			dirs = kOnward.ways[by];
		for (; dirs != 0; dirs &= dirs - 1)
		{
			const int d = kOnward.lowest[dirs];
			reach(node + ahead[d], ((d & 1) ? kDiagonal : kStraight) + (plain ? 0 : WaitBetween(cell, cell + kDirY[d] * grid.w + kDirX[d])), 1u << d);
		}
		if (!grid.twins.empty())
			for (int twin = grid.twins[(size_t)cell]; twin != cell; twin = grid.twins[(size_t)twin])
				reach(inLayer + grid.LayerOf(twin) * (h << shift), 0, 1u);
		if (jumps != nullptr && jumps->cells[(size_t)cell])
			for (const Jump &jump : jumps->list)
				if (jump.to == cell && NodeOf(jump.from) >= 0)
					// [Doruk-Aksoy] Whoever comes by a jump goes on every way.
					reach(NodeOf(jump.from), jump.cost, 0xffu);
	}
};

// [Doruk-Aksoy] Distances by node, and every node a flood reached in the order it did, so only those are cleared for the next map.
struct Distances
{
	struct Reached { int node, next; };	// next in its bucket, -1 for the last
	std::vector<uint16_t> dist;			// kUnreached where the flood has not come
	std::vector<Reached> reached;
	int count = 0;						// how many of reached are in use
	unsigned settledTo = 0;				// every node this far has its final distance
	bool exhausted = false;				// nothing further is left to reach
	void Clear(int size);
	void Swap(Distances &other)
	{
		dist.swap(other.dist);
		reached.swap(other.reached);
		std::swap(count, other.count);
		std::swap(settledTo, other.settledTo);
		std::swap(exhausted, other.exhausted);
	}
	// [Doruk-Aksoy] Whether spreading it again from the same place over the same links would tell a node nothing new.
	bool Final(int node) const { return exhausted || dist[(size_t)node] <= settledTo; }
};

// [Doruk-Aksoy] Spreads in order of distance with buckets, one for each distance a step can add.
class Flood : public Distances
{
public:

	// [Doruk-Aksoy] Starts over from sources; with wanted nodes it ends once it has settled them all or come most far, else once it has spread everywhere.
	void Start(int size, const std::vector<int> &sources, const std::vector<int> &wanted, unsigned most = kUnreached);
	bool Done() const { return waiting == 0 || (anyWanted && (wantedLeft == 0 || at > furthest)); }
	// [Doruk-Aksoy] Settles nodes until the budget is spent, which it takes them off, or the map is done.
	template <class G> void Run(const G &graph, int &budget)
	{
		// [Doruk-Aksoy] Kept in locals, since the compiler reads members again after every write through a pointer.
		uint16_t *const to = dist.data();
		uint8_t *const marks = anyWanted ? want.data() : nullptr;
		if (G::kKeepsWays && ways.size() != dist.size())
			ways.assign(dist.size(), 0xff);
		uint8_t *const by = ways.data();
		Reached *list = reached.data();
		int used = count, left = budget, open = waiting;
		unsigned now = at;
		while (left > 0 && open > 0 && !(marks != nullptr && (wantedLeft == 0 || now > furthest)))
		{
			int &head = heads[now & (kBuckets - 1)];
			if (head < 0)
			{
				now++;
				continue;
			}
			const int node = list[head].node;
			head = list[head].next;
			open--;
			// [Doruk-Aksoy] Reached again by a shorter way since it was queued.
			if (to[node] != now)
				continue;
			left--;
			if (marks != nullptr && marks[node])
			{
				marks[node] = 0;
				wantedLeft--;
			}
			// [Doruk-Aksoy] Room for all a node can reach, so nothing below checks for it.
			if ((size_t)used + kMostReached > reached.size())
			{
				reached.resize(reached.size() * 2 + kMostReached);
				list = reached.data();
			}
			graph.Each(node, G::kKeepsWays ? by[node] : 0xffu, [&](int there, int cost, unsigned way) {
				const unsigned distance = now + (unsigned)cost, was = to[there];
				if (distance >= was)
				{
					// [Doruk-Aksoy] Two shortest ways to it each go on their own way.
					if (G::kKeepsWays && distance == was)
						by[there] |= (uint8_t)way;
					return;
				}
				to[there] = (uint16_t)distance;
				if (G::kKeepsWays)
					by[there] = (uint8_t)way;
				list[used] = Reached{ there, heads[distance & (kBuckets - 1)] };
				heads[distance & (kBuckets - 1)] = used++;
				open++;
			});
		}
		settled += budget - left;
		budget = left;
		count = used;
		waiting = open;
		at = now;
		settledTo = now;
		exhausted = open == 0;
	}
	int Settled() const { return settled; }

private:
	// [Doruk-Aksoy] More than any step or jump costs.
	static const unsigned kBuckets = 256;
	// [Doruk-Aksoy] More than eight ways to four pockets each, the twins of a pocket's four cells on every other layer, and every jump there may be (kMostWays and sixteen for each of kMostPassages).
	static const int kMostReached = 256;

	int heads[kBuckets];			// each bucket's last one queued, -1 for none
	std::vector<uint8_t> ways;		// the directions of the last steps of a node's shortest ways, a bit each
	std::vector<uint8_t> want;
	std::vector<int> wants;			// the nodes want may still mark
	unsigned at = 0, furthest = kUnreached;
	int waiting = 0, wantedLeft = 0, settled = 0;
	bool anyWanted = false;
};

// [Doruk-Aksoy] The nodes monsters asked about lately, each once, which a map must reach.
class NodeUse
{
public:
	void Reset(int size);
	bool Sized() const { return !last.empty(); }
	void Note(int node, int tic);
	// [Doruk-Aksoy] Every node noted within keep tics of tic, forgetting the others.
	void Collect(int tic, int keep, std::vector<int> &out);
	int Count() const { return (int)nodes.size(); }

private:
	std::vector<int> last;
	std::vector<int> nodes;
};

// [Doruk-Aksoy] The directions from a cell that lead closer by a window's distances, a bit each: those of a shortest way with no slack, and with some also those that cost that much more.
unsigned ComputeNearDirs(const CellWindow &window, const std::vector<uint16_t> &dist, int cell, int slack);
// [Doruk-Aksoy] The same by the pockets' distances, going through the cell's own pocket where only another of its cells leads out.
unsigned ComputeFarDirs(const Grid &grid, const Links &links, const Pockets &pockets, const std::vector<uint16_t> &dist, int cell, int slack);

// [Doruk-Aksoy] The walk between two cells if nothing stood in the way, counted as the maps count.
int ComputeStraightCost(const Grid &grid, int from, int to);
// [Doruk-Aksoy] Which of the eight directions points nearest to an offset, 8 for none.
int ComputeDirToward(int64_t dx, int64_t dy);
// [Doruk-Aksoy] How many eighths of a turn the nearest of a set of directions is from one, 8 for an empty set.
int ComputeTurnBetween(unsigned dirs, int dir);

}} // namespace zx::smartchase

#endif // ZX_SMARTCHASE_FLOOD_COMPUTE_H
