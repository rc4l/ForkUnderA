// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Which polyobjects' parts each subsector holds as a frame draws them, and a stamp a subsector that only changes with its parts, so its polyobject BSP is built when first needed and kept while they stay.

#ifndef ZX_POLYPARTS_COMPUTE_H
#define ZX_POLYPARTS_COMPUTE_H

#include <vector>

namespace zx { namespace gamecopy {

// [Doruk-Aksoy] One polyobject's part in a subsector: the polyobject, which of its parts, and the serial of the split that made it.
struct PolyPart { int poly; int piece; unsigned serial; };

class PolyParts
{
public:
	// [Doruk-Aksoy] Forgets everything, for a level of `subsectors`.
	void Reset(int subsectors);

	// [Doruk-Aksoy] Starts the parts over; each Add names one, and End stamps the subsectors whose parts are not those they last held.
	void Begin();
	void Add(int sub, const PolyPart &part);
	void End();

	// [Doruk-Aksoy] The subsectors holding a part, each once, in the order first named.
	const std::vector<int> &Subsectors() const { return m_subs; }
	// [Doruk-Aksoy] Subsector sub's cell, a small index it keeps for the level, or -1 when it holds no part now.
	int CellOf(int sub) const;
	const std::vector<PolyPart> &PartsIn(int cell) const { return m_cells[cell].parts; }
	// [Doruk-Aksoy] Never 0, and another number each time the cell's parts change.
	unsigned StampOf(int cell) const { return m_cells[cell].stamp; }
	// [Doruk-Aksoy] Cells given out since the reset.
	int Cells() const { return (int)m_cells.size(); }

private:
	struct Cell
	{
		std::vector<PolyPart> parts, last;
		unsigned stamp = 0, pass = 0;
	};
	std::vector<int> m_cellOf;
	std::vector<Cell> m_cells;
	std::vector<int> m_subs;
	unsigned m_pass = 0, m_stamp = 0;
};

}} // namespace zx::gamecopy

#endif // ZX_POLYPARTS_COMPUTE_H
