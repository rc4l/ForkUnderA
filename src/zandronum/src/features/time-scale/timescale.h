// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO
//
// [MGOOOOOO] i_timescale: the tic clock run faster or slower than real time, offline only (see README.md).

#ifndef ZX_TIMESCALE_H
#define ZX_TIMESCALE_H

namespace zx { namespace timescale {

// [MGOOOOOO] Once a frame: the clock set to the setting's scale, or to real time in a netgame.
void Apply();

}} // namespace zx::timescale

#endif // ZX_TIMESCALE_H
