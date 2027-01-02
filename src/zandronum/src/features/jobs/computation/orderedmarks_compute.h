// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 Doruk-Aksoy
//
// [Doruk-Aksoy] A few items marked out of many, in any order and as often as liked, then taken once each in ascending order.

#ifndef ZX_ORDEREDMARKS_COMPUTE_H
#define ZX_ORDEREDMARKS_COMPUTE_H

#include <cstddef>
#include <cstdint>
#include <vector>

namespace zx { namespace jobs {

class OrderedMarks
{
public:
	// [Doruk-Aksoy] Room for items below `count`, those marked kept.
	void Grow(size_t count) { if (m_bits.size() < (count + 63) / 64) m_bits.resize((count + 63) / 64, 0); }
	void Clear() { m_bits.clear(); }
	void Mark(size_t i) { m_bits[i >> 6] |= uint64_t(1) << (i & 63); }
	// [Doruk-Aksoy] Hands each marked item to visit(size_t), leaving none marked.
	template <class F> void ComputeTake(F visit)
	{
		for (size_t w = 0; w < m_bits.size(); w++)
		{
			uint64_t bits = m_bits[w];
			m_bits[w] = 0;
			for (size_t i = w * 64; bits != 0; bits >>= 1, i++)
			{
				// [Doruk-Aksoy] A byte with none passed over at once, since a word seldom holds more than a few.
				while ((bits & 0xff) == 0) { bits >>= 8; i += 8; }
				if (bits & 1) visit(i);
			}
		}
	}

private:
	std::vector<uint64_t> m_bits;
};

}} // namespace zx::jobs

#endif // ZX_ORDEREDMARKS_COMPUTE_H
