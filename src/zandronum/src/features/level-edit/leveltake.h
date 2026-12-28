// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The engine's lines, sides and sectors taking over what the model added and removed; a slot added past the loaded ones is never moved, and one removed is kept for the next.

#ifndef ZX_LEVELTAKE_H
#define ZX_LEVELTAKE_H

#include "r_defs.h"
#include "features/level-edit/computation/leveledit_compute.h"

namespace zx { namespace leveledit {

// [Doruk-Aksoy] Every line and sector there is now is the map's own.
void BeginTaking();

// [Doruk-Aksoy] Each change in turn; the lines' vertices are left to whoever knows where those are.
void TakeChanges(const MapModel &model);

// [Doruk-Aksoy] The slots of a saved level past the map's own, whose looks the save gives back after.
void TakeSaved(const MapModel &model);

}} // namespace zx::leveledit

#endif
