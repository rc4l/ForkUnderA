// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] How many action specials there are, UZDoom's 0 to 301, and which numbers a table indexed by special, or a byte, can hold.

#ifndef ZX_LINESPECIALS_COMPUTE_H
#define ZX_LINESPECIALS_COMPUTE_H

namespace zx { namespace linespecials {

// [Doruk-Aksoy] One past UZDoom's highest action special (301), the size of every table indexed by special.
const int kLineSpecialCount = 302;

// [Doruk-Aksoy] Whether `num` names a slot of those tables; one past it does nothing and has no name.
bool ComputeSpecialKnown(int num);

// [Doruk-Aksoy] Whether `num` fits the byte the console's special, summon and cheat commands send, which UZDoom's numeric form also stops at.
bool ComputeSpecialFitsByte(int num);

}} // namespace zx::linespecials

#endif
