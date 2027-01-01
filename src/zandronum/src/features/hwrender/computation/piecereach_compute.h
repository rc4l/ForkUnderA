// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 Doruk-Aksoy
//
// [Doruk-Aksoy] Which stretches of the level's vertex buffer a view's walk reached, so its pass sends those alone rather than the whole level for the vertex shader to throw away.

#ifndef ZX_PIECEREACH_COMPUTE_H
#define ZX_PIECEREACH_COMPUTE_H

#include <vector>

#include "features/hwrender/computation/drawrun_compute.h"
#include "features/jobs/computation/orderedmarks_compute.h"

namespace zx { namespace hwrender {

// [Doruk-Aksoy] The level's pieces in the order their vertices lie, each filed under the subsector or sidedef a walk marks it reached by.
class PieceReach
{
public:
	void Clear();
	// [Doruk-Aksoy] The next piece, its vertices after every earlier one's; below 0 is no id, which every pass draws.
	void Add(unsigned first, unsigned count, int id);
	// [Doruk-Aksoy] The piece filed under another id, as its slot takes another surface.
	void Move(unsigned piece, int id);
	unsigned Pieces() const { return (unsigned)m_pieces.size(); }
	// [Doruk-Aksoy] The runs, in order, holding every piece of these ids and those of none, runs `bridge` vertices apart or nearer joined.
	void ComputeRuns(const int *ids, int count, unsigned bridge, std::vector<DrawRun> &runs);

private:
	struct Piece { unsigned first, count; int id, next, prev; };
	int &Head(int id);
	void Link(int piece, int id);
	void MarkList(int head);

	std::vector<Piece> m_pieces;
	std::vector<int> m_heads;             // [Doruk-Aksoy] each id's first piece, or -1
	int m_always = -1;
	std::vector<int> m_lists;             // [Doruk-Aksoy] the first pieces of the call in progress
	zx::jobs::OrderedMarks m_marked;      // [Doruk-Aksoy] the pieces of the call in progress
};

// [Doruk-Aksoy] The parts of ordered `runs` inside vertices [first, first + count), added to out.
void ComputeRunsWithin(const std::vector<DrawRun> &runs, unsigned first, unsigned count, std::vector<DrawRun> &out);

}} // namespace zx::hwrender

#endif // ZX_PIECEREACH_COMPUTE_H
