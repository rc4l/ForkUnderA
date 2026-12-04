// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_ACSFIELDS_H
#define ZX_ACSFIELDS_H

#include <cstdint>

#include "features/acs-fields/computation/fields_compute.h"
#include "features/acs-player-fields/playerfields.h"

class AActor;

namespace zx { namespace acsfields {

// [Doruk-Aksoy] fua_GetField: element `index` of the actor's field `name` as ACS reads it, 0 for an unknown field or index.
int32_t GetField(AActor *actor, const char *name, int index);

// [Doruk-Aksoy] fua_SetField: writes an int user_ variable or array element, or a player pawn's writable field through `writer`'s script; false for anything else.
bool SetField(AActor *actor, const char *name, int index, int32_t value, const zx::playerfields::PropertyWriter &writer);

}} // namespace zx::acsfields

#endif
