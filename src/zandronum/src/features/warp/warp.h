// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_WARP_H
#define ZX_WARP_H

#include "doomtype.h"
#include "tables.h"
#include "features/warp/computation/warp_compute.h"   // [Doruk-Aksoy] the WARPF flags

class AActor;

namespace zx { namespace warp {

// [Doruk-Aksoy] UZDoom's P_Thing_Warp: puts caller beside reference (or swaps them with WARPF_MOVEPTR), false when the spot is blocked or the test only asked.
bool ThingWarp(AActor *caller, AActor *reference, fixed_t xofs, fixed_t yofs, fixed_t zofs, angle_t angle, int flags,
	double heightOffset, double radiusOffset, angle_t pitch);

}} // namespace zx::warp

#endif // ZX_WARP_H
