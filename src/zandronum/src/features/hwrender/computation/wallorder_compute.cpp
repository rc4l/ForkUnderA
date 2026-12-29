// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/hwrender/computation/wallorder_compute.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace zx { namespace hwrender {

// [Doruk-Aksoy] How many walls of a group are tried as the one that divides it.
static const unsigned kRootsTried = 12;

double ComputeWallSide(const WallLine &w, double x, double y)
{
	const double dx = (double)w.x2 - w.x1, dy = (double)w.y2 - w.y1, len = std::sqrt(dx * dx + dy * dy);
	return len > 0.0 ? ((x - w.x1) * dy - (y - w.y1) * dx) / len : 0.0;
}

// [Doruk-Aksoy] Where a draw goes in the order a wall divides: ahead of the wall, with it, or after it.
enum WallPart { kBeyond, kOnWall, kNear };

// [Doruk-Aksoy] A wall as the eye sees it, its line kept as a unit normal towards the eye so placing a draw costs no square root, and no use when the eye sees it edge on.
struct RootWall
{
	bool   divides;
	double nx, ny, d;
	double Side(double x, double y) const { return x * nx + y * ny - d; }
};

static RootWall RootOf(const WallLine &w, float eyeX, float eyeY)
{
	const double eye = ComputeWallSide(w, eyeX, eyeY);
	if (eye <= kWallOnLine && eye >= -kWallOnLine) return { false, 0.0, 0.0, 0.0 };
	const double dx = (double)w.x2 - w.x1, dy = (double)w.y2 - w.y1, scale = (eye > 0.0 ? 1.0 : -1.0) / std::sqrt(dx * dx + dy * dy);
	const double nx = dy * scale, ny = -dx * scale;
	return { true, nx, ny, w.x1 * nx + w.y1 * ny };
}

// [Doruk-Aksoy] Which part of the root's order an item takes, `split` set when it is a wall reaching past the root's line on both sides.
static WallPart PartOf(const RootWall &root, const WallOrderItem &it, bool &split)
{
	split = false;
	if (it.overlay) return kNear;
	const double centre = root.Side(it.x, it.y);
	double lo = centre, hi = centre;
	if (it.wall != NULL)
	{
		const double a = root.Side(it.wall->x1, it.wall->y1), b = root.Side(it.wall->x2, it.wall->y2);
		lo = std::min(a, b); hi = std::max(a, b);
	}
	if (lo >= -kWallOnLine && hi <= kWallOnLine) return kOnWall;
	if (hi <= kWallOnLine) return kBeyond;
	if (lo >= -kWallOnLine) return kNear;
	split = true;
	return centre < 0.0 ? kBeyond : kNear;
}

// [Doruk-Aksoy] The wall of `walls` whose line crosses the fewest others, the most evenly dividing of those, or one that divides nothing when the eye sees every one tried edge on.
static RootWall PickRoot(const std::vector<WallOrderItem> &items, const std::vector<unsigned> &walls, float eyeX, float eyeY)
{
	RootWall best = { false, 0.0, 0.0, 0.0 };
	long long bestCost = 0;
	const size_t n = walls.size(), tried = std::min<size_t>(n, kRootsTried);
	for (size_t k = 0; k < tried; k++)
	{
		const RootWall root = RootOf(*items[walls[(2 * k + 1) * n / (2 * tried)]].wall, eyeX, eyeY);
		if (!root.divides) continue;
		long long splits = 0, balance = 0;
		for (unsigned w : walls)
		{
			bool split;
			const WallPart part = PartOf(root, items[w], split);
			splits += split ? 1 : 0;
			balance += part == kBeyond ? 1 : part == kNear ? -1 : 0;
		}
		const long long cost = splits * (long long)(n + 1) + (balance < 0 ? -balance : balance);
		if (!best.divides || cost < bestCost) { best = root; bestCost = cost; }
	}
	return best;
}

void ComputeWallOrder(const std::vector<WallOrderItem> &items, float eyeX, float eyeY, std::vector<unsigned> &order, WallOrderScratch &scratch)
{
	const unsigned n = (unsigned)items.size();
	order.resize(n);
	for (unsigned i = 0; i < n; i++) order[i] = i;
	std::vector<WallOrderScratch::Span> &spans = scratch.spans;
	spans.clear();
	for (unsigned i = 0, end; i < n; i = end)
	{
		for (end = i + 1; end < n && items[end].run == items[i].run; ) end++;
		spans.push_back({ i, end - i });
	}
	// [Doruk-Aksoy] A stack of its own rather than a call per wall, as a level can show hundreds.
	while (!spans.empty())
	{
		const WallOrderScratch::Span s = spans.back();
		spans.pop_back();
		if (s.count < 2) continue;
		scratch.walls.clear();
		for (unsigned i = s.first; i < s.first + s.count; i++) if (items[order[i]].wall != NULL) scratch.walls.push_back(order[i]);
		if (scratch.walls.empty()) continue;
		const RootWall root = PickRoot(items, scratch.walls, eyeX, eyeY);
		if (!root.divides) continue;
		// [Doruk-Aksoy] What is beyond stays in place, and the other two follow it, each still back to front.
		scratch.on.clear(); scratch.close.clear();
		unsigned w = s.first;
		for (unsigned i = s.first; i < s.first + s.count; i++)
		{
			bool split;
			const unsigned it = order[i];
			const WallPart part = PartOf(root, items[it], split);
			if (part == kBeyond) order[w++] = it;
			else (part == kOnWall ? scratch.on : scratch.close).push_back(it);
		}
		const unsigned beyond = w - s.first;
		// [Doruk-Aksoy] The walls on the line before what else stands on it, as UZDoom draws the root and then its equals.
		for (int pass = 0; pass < 2; pass++)
			for (unsigned it : scratch.on) if ((items[it].wall != NULL) == (pass == 0)) order[w++] = it;
		for (unsigned it : scratch.close) order[w++] = it;
		spans.push_back({ s.first, beyond });
		spans.push_back({ s.first + s.count - (unsigned)scratch.close.size(), (unsigned)scratch.close.size() });
	}
}

} }   // namespace zx::hwrender
