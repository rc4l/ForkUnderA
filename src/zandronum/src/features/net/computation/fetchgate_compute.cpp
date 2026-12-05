// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/net/computation/fetchgate_compute.h"

namespace zx { namespace net {

bool FetchGate::Enter()
{
	// [Doruk-Aksoy] Counted before the look, so a Close between the two still waits for this fetch to leave.
	m_active.fetch_add(1);
	if (m_closed.load())
	{
		m_active.fetch_sub(1);
		return false;
	}
	return true;
}

void FetchGate::Leave()
{
	m_active.fetch_sub(1);
}

}} // namespace zx::net
