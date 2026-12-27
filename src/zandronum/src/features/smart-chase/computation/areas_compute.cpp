// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/smart-chase/computation/areas_compute.h"

#include <algorithm>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

namespace zx { namespace smartchase {

namespace {

// [Doruk-Aksoy] Pockets one step of the budget clears or looks through, about the time of settling one.
const size_t kAtOnce = 32;

} // namespace

int Areas::Build(const PocketGraph &graph)
{
	running = false;
	stale = true;
	int all = INT_MAX;
	Run(graph, all);
	return count;
}

void Areas::Run(const PocketGraph &graph, int &budget)
{
	const std::vector<uint32_t> &links = graph.pockets.links;
	if (stale && !running && budget > 0)
	{
		running = true;
		stale = false;
		fresh.resize(links.size());
		since.clear();
		cleared = at = 0;
		count = 0;
	}
	while (running && budget > 0)
	{
		budget--;
		if (cleared < fresh.size())
		{
			const size_t end = std::min(fresh.size(), cleared + kAtOnce);
			std::fill(fresh.begin() + cleared, fresh.begin() + end, 0);
			cleared = end;
			continue;
		}
		if (!stack.empty())
		{
			const int node = stack.back();
			stack.pop_back();
			graph.Each(node, [this](int to, int) {
				if (fresh[(size_t)to] != 0)
					return;
				fresh[(size_t)to] = count;
				stack.push_back(to);
			});
			continue;
		}
		const size_t end = std::min(fresh.size(), at + kAtOnce);
		while (at < end && (fresh[at] != 0 || links[at] == 0))
			at++;
		if (at < end)
		{
			fresh[at] = ++count;
			stack.push_back((int)at);
		}
		else if (at == fresh.size())
		{
			running = false;
			numbering++;
			of.swap(fresh);
			parent.resize((size_t)count + 1);
			for (int k = 0; k <= count; k++)
				parent[(size_t)k] = k;
			for (const Rect &blocks : since)
				Join(graph, blocks);
		}
	}
}

void Areas::Reread(const PocketGraph &graph, const Rect &rect, int layer)
{
	// [Doruk-Aksoy] A cell's links reach into the next block, whose pockets were read again too.
	const int down = layer * graph.grid.h;
	const Rect blocks = { std::max(0, rect.i0 / 2 - 1), std::max(0, (rect.j0 + down) / 2 - 1), std::min(graph.pockets.w - 1, rect.i1 / 2 + 1), std::min(graph.pockets.h - 1, (rect.j1 + down) / 2 + 1) };
	Join(graph, blocks);
	if (running)
		since.push_back(blocks);
	stale = true;
}

void Areas::Join(const PocketGraph &graph, const Rect &blocks)
{
	const Pockets &pockets = graph.pockets;
	numbering++;
	auto each = [&](auto take) {
		for (int j = blocks.j0; j <= blocks.j1; j++)
			for (int node = (j * pockets.w + blocks.i0) * 4; node < (j * pockets.w + blocks.i1 + 1) * 4; node++)
				take(node);
	};
	auto areaOf = [this](int node) {
		int32_t &area = of[(size_t)node];
		if (area == 0)
		{
			area = (int32_t)parent.size();
			parent.push_back(area);
		}
		// [Doruk-Aksoy] Straight to its area's number from now on.
		return area = Root(area);
	};
	each([&](int node) {
		if (pockets.links[(size_t)node] == 0)
			of[(size_t)node] = 0;
	});
	each([&](int node) {
		graph.Each(node, [&](int to, int) {
			const int a = areaOf(node), b = areaOf(to);
			parent[(size_t)std::max(a, b)] = std::min(a, b);
			joined += a != b;
		});
	});
}

bool Areas::Within(const Areas &wider) const
{
	std::map<int, int> there;
	for (int node = 0; node < (int)of.size(); node++)
	{
		const int here = Of(node);
		if (here != 0 && (wider.Of(node) == 0 || there.insert(std::make_pair(here, wider.Of(node))).first->second != wider.Of(node)))
			return false;
	}
	return true;
}

}} // namespace zx::smartchase
