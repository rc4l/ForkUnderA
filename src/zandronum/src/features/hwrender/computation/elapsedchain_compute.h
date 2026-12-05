// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] GL's passes timed by one elapsed query between each two pass boundaries, as its elapsed queries cannot nest and Mesa's d3d12 driver rounds timestamps to 137 s (dggputimer.cpp).

#ifndef ZX_ELAPSEDCHAIN_COMPUTE_H
#define ZX_ELAPSEDCHAIN_COMPUTE_H

namespace zx { namespace hwrender {

class ElapsedChain
{
public:
	static const int kSegments = 256;
	enum Span { kWaiting, kRead, kLost };
	// [Doruk-Aksoy] The segment slot a boundary ends and the one it begins (-1 for none), and the boundary's mark.
	struct Step { int end; int begin; long long mark; };

	static int Slot(long long mark) { return (int)(mark % kSegments); }
	// [Doruk-Aksoy] A pass boundary, depthDelta +1 at a begin and -1 at an end; a segment runs while any pass is open.
	Step Mark(int depthDelta);
	// [Doruk-Aksoy] The ms of the segments from mark begin to mark end, read(slot, ms) asked once for each segment not yet read.
	template <class Read>
	Span SpanMs(long long begin, long long end, double &ms, Read &&read)
	{
		if (m_next - begin > kSegments) return kLost;
		if (end < begin) return kWaiting;
		double sum = 0.0;
		for (long long k = begin; k < end; k++)
		{
			const int s = Slot(k);
			if (!m_stored[s])
			{
				if (!read(s, m_ms[s])) return kWaiting;
				m_stored[s] = true;
			}
			sum += m_ms[s];
		}
		ms = sum;
		return kRead;
	}

private:
	long long m_next = 0;
	int m_depth = 0;
	double m_ms[kSegments] = {};
	bool m_stored[kSegments] = {};
};

}} // namespace zx::hwrender

#endif // ZX_ELAPSEDCHAIN_COMPUTE_H
