// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/frame/computation/frameclock_compute.h"

namespace zx { namespace frame {

unsigned int ComputeFrameClock(int pinnedMs, unsigned int nowMs)
{
	return pinnedMs > 0 ? (unsigned int)pinnedMs : nowMs;
}

long long ComputePinnedTicFrac(int pinnedThousandths, long long fracRaw)
{
	return pinnedThousandths >= 0 ? (long long)pinnedThousandths * 65536 / 1000 : fracRaw;
}

}} // namespace zx::frame
