// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/hwrender/computation/elapsedchain_compute.h"

namespace zx { namespace hwrender {

ElapsedChain::Step ElapsedChain::Mark(int depthDelta)
{
	Step s = { m_depth > 0 ? Slot(m_next - 1) : -1, -1, m_next };
	m_depth += depthDelta;
	if (m_depth < 0) m_depth = 0;
	if (m_depth > 0)
	{
		s.begin = Slot(m_next);
		// [Doruk-Aksoy] The slot's query is begun again, so the time read from its last use goes.
		m_stored[s.begin] = false;
	}
	m_next++;
	return s;
}

}} // namespace zx::hwrender
