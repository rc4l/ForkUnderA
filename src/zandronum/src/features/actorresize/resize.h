// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_ACTORRESIZE_RESIZE_H
#define ZX_ACTORRESIZE_RESIZE_H

#include "basictypes.h"   // [Doruk-Aksoy] fixed_t

class AActor;

namespace zx { namespace actorresize {

// [Doruk-Aksoy] Gives `actor` this radius and height (AActor::SetSize, undone where `testpos` finds it doesn't fit) and sends what changed, on a server;
// what A_SetSize, SetActorProperty's APROP_Radius and APROP_Height, and fua_SetActorSize share.
bool ResizeActor(AActor *actor, fixed_t radius, fixed_t height, bool testpos);

}} // namespace zx::actorresize

#endif
