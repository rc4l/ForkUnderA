// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

#include "groupmarks_compute.h"

namespace zx { namespace netsnapshot {

SnapGroupMarks::SnapGroupMarks(unsigned int ids)
	: m_groups(ids, 0), m_listed(ids, 0), m_marked(0)
{
}

void SnapGroupMarks::Mark(unsigned int id, uint32_t groups)
{
	if (groups == 0)
		return;
	if (m_groups[id] == 0)
		++m_marked;
	if (m_listed[id] == 0)
	{
		m_listed[id] = 1;
		m_ids.push_back((uint16_t)id);
	}
	m_groups[id] |= groups;
}

void SnapGroupMarks::Unmark(unsigned int id, uint32_t groups)
{
	if (m_groups[id] == 0)
		return;
	m_groups[id] &= ~groups;
	if ((m_groups[id] == 0) && (--m_marked == 0))
		Clear();
}

void SnapGroupMarks::Clear()
{
	for (uint16_t id : m_ids)
	{
		m_groups[id] = 0;
		m_listed[id] = 0;
	}
	m_ids.clear();
	m_marked = 0;
}

}} // namespace zx::netsnapshot
