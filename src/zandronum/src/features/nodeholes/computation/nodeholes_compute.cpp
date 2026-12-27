// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/nodeholes/computation/nodeholes_compute.h"

#include <algorithm>
#include <cstddef>
#include <unordered_map>

namespace zx { namespace nodeholes {

NodeGaps ComputeNodeGaps(const std::vector<LooseMiniseg> &segs)
{
	NodeGaps out;
	const int count = (int)segs.size();
	std::vector<bool> used(segs.size(), false);
	// [Doruk-Aksoy] The minisegs by the vertex they start at, so a map full of loose ones is no square of their number.
	std::unordered_map<int, std::vector<int> > startingAt;
	for (int i = 0; i < count; i++) startingAt[segs[i].v1].push_back(i);
	// [Doruk-Aksoy] The first unused miniseg of i's sector starting where `after` ends, and ending at `end` unless that is negative; -1 for none.
	const auto following = [&](int after, int i, int end)
	{
		for (int next : startingAt[segs[after].v2])
			if (!used[next] && segs[next].sector == segs[i].sector && (end < 0 || segs[next].v2 == end)) return next;
		return -1;
	};
	for (int i = 0; i < count; i++)
	{
		if (used[i]) continue;
		const int other = following(i, i, segs[i].v1);
		if (other < 0 || other == i) continue;
		used[i] = used[other] = true;
		out.partners.push_back(std::make_pair(i, other));
	}
	for (int i = 0; i < count; i++)
	{
		if (used[i]) continue;
		std::vector<int> loop(1, i);
		used[i] = true;
		// [Doruk-Aksoy] Each edge followed by an unused one of the same sector starting where it ends, until the loop closes or none does.
		for (int next = i; segs[loop.back()].v2 != segs[i].v1 && (next = following(loop.back(), i, -1)) >= 0; loop.push_back(next)) used[next] = true;
		if (loop.size() > 2 && segs[loop.back()].v2 == segs[i].v1) out.loops.push_back(loop);
	}
	return out;
}

// [Doruk-Aksoy] Twice the area of a, b, c, positive when they turn left.
static double Turn(const HolePoint &a, const HolePoint &b, const HolePoint &c)
{
	return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}

static bool SamePlace(const HolePoint &a, const HolePoint &b) { return a.x == b.x && a.y == b.y; }

// [Doruk-Aksoy] Whether the corner at i of a left-turning ring can be cut off: it turns left and holds none of the ring's other corners.
static bool IsEar(const std::vector<HolePoint> &ring, size_t i)
{
	const size_t n = ring.size();
	const HolePoint &a = ring[(i + n - 1) % n], &b = ring[i], &c = ring[(i + 1) % n];
	if (Turn(a, b, c) <= 0) return false;
	for (const HolePoint &p : ring)
		if (!SamePlace(p, a) && !SamePlace(p, b) && !SamePlace(p, c) && Turn(a, b, p) >= 0 && Turn(b, c, p) >= 0 && Turn(c, a, p) >= 0) return false;
	return true;
}

std::vector<HolePoint> ComputePolygonTriangles(std::vector<HolePoint> ring)
{
	std::vector<HolePoint> out;
	double area = 0;
	for (size_t i = 1; i + 1 < ring.size(); i++) area += Turn(ring[0], ring[i], ring[i + 1]);
	if (area < 0) std::reverse(ring.begin(), ring.end());
	while (ring.size() > 2)
	{
		size_t i = 0;
		while (i < ring.size() && !IsEar(ring, i)) i++;
		// [Doruk-Aksoy] Nothing left to cut: the rest is a line, or crosses itself.
		if (i == ring.size()) break;
		const size_t n = ring.size();
		out.push_back(ring[(i + 1) % n]);
		out.push_back(ring[i]);
		out.push_back(ring[(i + n - 1) % n]);
		ring.erase(ring.begin() + (std::ptrdiff_t)i);
	}
	return out;
}

std::vector<HoleFill> ComputeHoleFills(const std::vector<LooseMiniseg> &segs, const NodeGaps &gaps)
{
	std::vector<HoleFill> out;
	for (const std::vector<int> &loop : gaps.loops)
	{
		std::vector<HolePoint> ring;
		for (int i : loop) ring.push_back(segs[i].start);
		const std::vector<HolePoint> triangles = ComputePolygonTriangles(ring);
		if (triangles.empty()) continue;
		std::vector<int> subs;
		for (int i : loop)
			if (segs[i].drawn && std::find(subs.begin(), subs.end(), segs[i].subsector) == subs.end()) subs.push_back(segs[i].subsector);
		for (size_t s = 0; s < subs.size(); s++) out.push_back({ subs[s], s == 0, triangles });
	}
	return out;
}

}} // namespace zx::nodeholes
