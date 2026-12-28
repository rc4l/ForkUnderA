// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Which parts of a level are linked to one another, kept while the level moves: a way that opened counts at once, one that closed once a new numbering has spread over the level.
#ifndef ZX_SMARTCHASE_AREAS_COMPUTE_H
#define ZX_SMARTCHASE_AREAS_COMPUTE_H

#include "features/smart-chase/computation/flood_compute.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace zx { namespace smartchase {

class Areas
{
public:
	// [Doruk-Aksoy] Numbers the whole level at once and returns how many areas it has.
	int Build(const PocketGraph &graph);
	// [Doruk-Aksoy] A pocket's area, 0 when it is linked to nothing; two that differ never have a route between them.
	int Of(int node) const { return Root(of[(size_t)node]); }
	// [Doruk-Aksoy] Joins what a layer's rect of cells links now that its pockets were read again, and asks for a new numbering to find what came apart.
	void Reread(const PocketGraph &graph, const Rect &rect, int layer);
	// [Doruk-Aksoy] Spreads a numbering that was asked for until it is done or the budget is spent, which it takes its steps off.
	void Run(const PocketGraph &graph, int &budget);
	bool Settled() const { return !stale && !running; }
	// [Doruk-Aksoy] Goes up whenever a pocket's area may have another number than before.
	int Numbering() const { return numbering; }
	// [Doruk-Aksoy] Goes up whenever two areas became one, and also where a place that was linked to nothing is linked again.
	unsigned Joined() const { return joined; }
	// [Doruk-Aksoy] Whether every two pockets of one area here are of one area there too.
	bool Within(const Areas &wider) const;

private:
	int Root(int area) const
	{
		while (parent[(size_t)area] != area)
			area = parent[(size_t)area];
		return area;
	}
	void Join(const PocketGraph &graph, const Rect &blocks);

	std::vector<int32_t> of;		// by pocket, a number parent leads to its area's
	std::vector<int32_t> parent;
	std::vector<int32_t> fresh;		// the numbering under way
	std::vector<int> stack;
	std::vector<Rect> since;		// blocks read again since it began
	size_t cleared = 0, at = 0;
	int count = 0, numbering = 0;
	unsigned joined = 0;
	bool stale = false, running = false;
};

}} // namespace zx::smartchase

#endif // ZX_SMARTCHASE_AREAS_COMPUTE_H
