// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_ACSPOSITION_H
#define ZX_ACSPOSITION_H

#include <cstdint>

class AActor;

namespace zx { namespace acsposition {

// [Doruk-Aksoy] fua_SetActorOrigin: puts `actor` at (x, y, z), ACS fixed point, whether it fits there or not, sliding there over the tic unless snapped (OriginFlag).
int SetActorOrigin(AActor *actor, int32_t x, int32_t y, int32_t z, int flags);

// [Doruk-Aksoy] fua_SetActorSize: A_SetSize's resize, a negative dimension kept; 0 when `testpos` found it wouldn't fit, which undoes it.
int SetActorSize(AActor *actor, int32_t radius, int32_t height, bool testpos);

}} // namespace zx::acsposition

#endif
