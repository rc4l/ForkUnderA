// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_WEAPONMOVE_COMPUTE_H
#define ZX_WEAPONMOVE_COMPUTE_H

#include <cstdint>

namespace zx { namespace decorateuzdoom {

// [Doruk-Aksoy] A weapon's height in raw 16.16 after a tic of A_Lower: speed whole units down, or the bottom at once on an instant switch (uzdoom@42f3ccc602).
int64_t ComputeLoweredWeaponY(int64_t y, int speed, bool instant, int64_t bottom);

// [Doruk-Aksoy] Its height after a tic of A_Raise: speed whole units up, stopping at the top, which means it is raised.
int64_t ComputeRaisedWeaponY(int64_t y, int speed, int64_t top);

}} // namespace zx::decorateuzdoom

#endif // ZX_WEAPONMOVE_COMPUTE_H
