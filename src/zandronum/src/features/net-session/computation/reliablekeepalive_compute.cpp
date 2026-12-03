// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/net-session/computation/reliablekeepalive_compute.h"

namespace zx { namespace net {

bool ComputeReliableKeepalive(ReliableWatch &watch, int sequence, int gametic, int quietTics)
{
	if (sequence != watch.sequence)
	{
		watch.sequence = sequence;
		watch.sinceTic = gametic;
		return false;
	}
	if (gametic - watch.sinceTic < quietTics) return false;
	watch.sinceTic = gametic;
	return true;
}

}} // namespace zx::net
