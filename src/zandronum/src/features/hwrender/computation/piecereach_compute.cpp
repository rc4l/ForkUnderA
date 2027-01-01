// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 Doruk-Aksoy
//
// [Doruk-Aksoy] See piecereach_compute.h.

#include "features/hwrender/computation/piecereach_compute.h"
#include "features/actor-layout/actorprefetch.h"   // [Doruk-Aksoy] PrefetchAhead

#include <algorithm>
#include <cstddef>

namespace zx { namespace hwrender {

void PieceReach::Clear()
{
	m_pieces.clear();
	m_heads.clear();
	m_marked.Clear();
	m_always = -1;
}

int &PieceReach::Head(int id)
{
	if (id < 0) return m_always;
	if ((size_t)id >= m_heads.size()) m_heads.resize((size_t)id + 1, -1);
	return m_heads[(size_t)id];
}

void PieceReach::Link(int piece, int id)
{
	int &head = Head(id);
	Piece &p = m_pieces[(size_t)piece];
	p.id = id;
	p.prev = -1;
	p.next = head;
	if (head >= 0) m_pieces[(size_t)head].prev = piece;
	head = piece;
}

void PieceReach::Add(unsigned first, unsigned count, int id)
{
	m_pieces.push_back({ first, count, id, -1, -1 });
	m_marked.Grow(m_pieces.size());
	Link((int)m_pieces.size() - 1, id);
}

void PieceReach::Move(unsigned piece, int id)
{
	if (piece >= m_pieces.size()) return;
	const Piece p = m_pieces[piece];
	// [Doruk-Aksoy] Any id below 0 is the same as none.
	if (p.id == id || (p.id < 0 && id < 0)) return;
	if (p.prev >= 0) m_pieces[(size_t)p.prev].next = p.next;
	else Head(p.id) = p.next;
	if (p.next >= 0) m_pieces[(size_t)p.next].prev = p.prev;
	Link((int)piece, id);
}

void PieceReach::MarkList(int head)
{
	for (int k = head; k >= 0; k = m_pieces[(size_t)k].next) m_marked.Mark((size_t)k);
}

void PieceReach::ComputeRuns(const int *ids, int count, unsigned bridge, std::vector<DrawRun> &runs)
{
	runs.clear();
	MarkList(m_always);
	// [Doruk-Aksoy] Each id's list begun in one pass and followed in the next, a piece at a time, so the pieces are fetched ahead.
	m_lists.clear();
	for (int i = 0; i < count; i++)
		if (ids[i] >= 0 && (size_t)ids[i] < m_heads.size() && m_heads[(size_t)ids[i]] >= 0) m_lists.push_back(m_heads[(size_t)ids[i]]);
	const int lists = (int)m_lists.size();
	for (int i = 0; i < lists; i++)
	{
		zx::actorlayout::PrefetchAhead(i, lists, sizeof(Piece), [this](int k) { return &m_pieces[(size_t)m_lists[(size_t)k]]; });
		MarkList(m_lists[(size_t)i]);
	}
	m_marked.ComputeTake([this, bridge, &runs](size_t piece)
	{
		const Piece &p = m_pieces[piece];
		if (!runs.empty() && p.first - (runs.back().first + runs.back().count) <= bridge)
			runs.back().count = p.first + p.count - runs.back().first;
		else runs.push_back({ p.first, p.count });
	});
}

void ComputeRunsWithin(const std::vector<DrawRun> &runs, unsigned first, unsigned count, std::vector<DrawRun> &out)
{
	const unsigned end = first + count;
	auto run = std::partition_point(runs.begin(), runs.end(), [first](const DrawRun &r) { return r.first + r.count <= first; });
	for (; run != runs.end() && run->first < end; ++run)
	{
		const unsigned from = std::max(run->first, first), to = std::min(run->first + run->count, end);
		if (from < to) out.push_back({ from, to - from });
	}
}

}} // namespace zx::hwrender
