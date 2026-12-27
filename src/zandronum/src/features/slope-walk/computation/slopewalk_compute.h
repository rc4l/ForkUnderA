// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] Whether a walker just off its floor is still walking a slope, not falling.

#ifndef ZX_SLOPEWALK_COMPUTE_H
#define ZX_SLOPEWALK_COMPUTE_H

#include <cstdint>

namespace zx { namespace slopewalk {

// [Doruk-Aksoy] 16.16 rounding of a plane's height and of the point a line's opening is taken at.
constexpr int64_t kDropSlack = 16;

// [Doruk-Aksoy] Whether a walker `gap` over its floor got there by drifting at (velx, vely) along a plane of normal (a, b, c) for a tic: never on a level plane, nor while it rises.
bool ComputeDriftedOff(int64_t gap, int64_t velx, int64_t vely, int64_t velz, int64_t a, int64_t b, int64_t c);

}} // namespace zx::slopewalk

#endif // ZX_SLOPEWALK_COMPUTE_H
