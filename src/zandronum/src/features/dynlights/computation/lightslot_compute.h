// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Small numbers that name lights while they live, so a list of lights still names the same ones when others come and go.

#ifndef ZX_LIGHTSLOT_COMPUTE_H
#define ZX_LIGHTSLOT_COMPUTE_H

#include <vector>

namespace zx { namespace dynlights {

// [Doruk-Aksoy] The slots handed out so far, and those given back, which are handed out again first.
struct SlotPool
{
	int made = 0;
	std::vector<int> free;
};

// [Doruk-Aksoy] A slot nobody holds.
int ComputeTakeSlot(SlotPool &pool);
// [Doruk-Aksoy] A slot given back.
void ComputeGiveSlot(SlotPool &pool, int slot);

}} // namespace zx::dynlights

#endif // ZX_LIGHTSLOT_COMPUTE_H
