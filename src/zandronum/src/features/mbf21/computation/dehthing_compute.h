// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] DeHackEd thing fields MBF21 added: the "Blood color" table (uzdoom@dfd51ec6d).

#ifndef ZX_DEHTHING_COMPUTE_H
#define ZX_DEHTHING_COMPUTE_H

namespace zx { namespace mbf21 {

// [Doruk-Aksoy] A "Blood color" number's colour as 0xAARRGGBB: 0 for 0 (Doom's red) or any number past the table's nine.
unsigned ComputeDehBloodColor(long value);

}} // namespace zx::mbf21

#endif
