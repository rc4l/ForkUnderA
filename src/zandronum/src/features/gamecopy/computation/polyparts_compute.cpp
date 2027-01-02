// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/gamecopy/computation/polyparts_compute.h"

#include <algorithm>

namespace zx { namespace gamecopy {

void PolyParts::Reset(int subsectors)
{
	m_cellOf.assign(subsectors, -1);
	m_cells.clear();
	m_subs.clear();
}

void PolyParts::Begin()
{
	m_pass++;
	m_subs.clear();
}

void PolyParts::Add(int sub, const PolyPart &part)
{
	int &at = m_cellOf[sub];
	if (at < 0)
	{
		at = (int)m_cells.size();
		m_cells.emplace_back();
	}
	Cell &cell = m_cells[at];
	if (cell.pass != m_pass)
	{
		cell.pass = m_pass;
		cell.last.swap(cell.parts);
		cell.parts.clear();
		m_subs.push_back(sub);
	}
	cell.parts.push_back(part);
}

void PolyParts::End()
{
	for (int sub : m_subs)
	{
		Cell &cell = m_cells[m_cellOf[sub]];
		// [Doruk-Aksoy] A serial names one split of one polyobject, so with the part's number it names the part.
		const bool same = cell.stamp != 0 && cell.parts.size() == cell.last.size() &&
			std::equal(cell.parts.begin(), cell.parts.end(), cell.last.begin(),
				[](const PolyPart &a, const PolyPart &b) { return a.serial == b.serial && a.piece == b.piece; });
		if (!same) cell.stamp = ++m_stamp;
	}
}

int PolyParts::CellOf(int sub) const
{
	if (sub < 0 || sub >= (int)m_cellOf.size()) return -1;
	const int at = m_cellOf[sub];
	return at >= 0 && m_cells[at].pass == m_pass ? at : -1;
}

}} // namespace zx::gamecopy
