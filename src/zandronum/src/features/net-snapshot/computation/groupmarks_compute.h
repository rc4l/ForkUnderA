// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO
//
// Description: Field groups marked by entity id, the ids marked kept beside them, so emptying them
// costs what was marked and not the whole id space. Pure: clienttrack.cpp keeps by it the groups a
// client was sent since its newest ack, and those a datagram lost without proof leaves in doubt.
//

#ifndef __SNAP_GROUPMARKS_COMPUTE_H__
#define __SNAP_GROUPMARKS_COMPUTE_H__

#include <cstdint>
#include <vector>

namespace zx { namespace netsnapshot {

class SnapGroupMarks
{
public:
	explicit SnapGroupMarks(unsigned int ids);
	bool Any() const { return m_marked != 0; }
	uint32_t Of(unsigned int id) const { return m_groups[id]; }
	void Mark(unsigned int id, uint32_t groups);
	void Unmark(unsigned int id, uint32_t groups);
	void Clear();

private:
	std::vector<uint32_t> m_groups;
	// [MGOOOOOO] Every id whose groups are marked, one unmarked and marked again twice.
	std::vector<uint16_t> m_ids;
	unsigned int m_marked;
};

}} // namespace zx::netsnapshot

#endif // __SNAP_GROUPMARKS_COMPUTE_H__
