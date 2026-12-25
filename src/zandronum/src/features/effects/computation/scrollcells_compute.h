// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] Which parts of the map hold a scrolling floor, so an effect resting anywhere else need not look for one.
#ifndef ZX_SCROLLCELLS_COMPUTE_H
#define ZX_SCROLLCELLS_COMPUTE_H

#include <cstddef>
#include <cstdint>
#include <vector>

namespace zx { namespace effects {

// [Doruk-Aksoy] A box in 16.16 map units.
struct ScrollBox { int64_t left, bottom, right, top; };

class ScrollCells
{
public:
	// [Doruk-Aksoy] Covers bounds with unmarked cells.
	void Reset(const ScrollBox &bounds);

	// [Doruk-Aksoy] Marks every cell box touches, one outside the bounds at their edge.
	void Mark(const ScrollBox &box);

	// [Doruk-Aksoy] Whether a marked box could touch this one: true for every box that does, and for some near one.
	bool ComputeNear(const ScrollBox &box) const;

private:
	struct Span { size_t left, bottom, right, top; };
	Span ComputeSpan(const ScrollBox &box) const;

	int64_t x = 0, y = 0;
	size_t columns = 1, rows = 1;
	std::vector<unsigned char> cells = std::vector<unsigned char>(1, 0);
};

}} // namespace zx::effects

#endif
