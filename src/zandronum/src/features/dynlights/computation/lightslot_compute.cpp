// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/dynlights/computation/lightslot_compute.h"

namespace zx { namespace dynlights {

int ComputeTakeSlot(SlotPool &pool)
{
	if (pool.free.empty()) return pool.made++;
	const int slot = pool.free.back();
	pool.free.pop_back();
	return slot;
}

void ComputeGiveSlot(SlotPool &pool, int slot)
{
	pool.free.push_back(slot);
}

}} // namespace zx::dynlights
