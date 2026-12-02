// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] sv_autocompat and the compat rules it reaches, read by the engine's missile, floor-changer and Z-movement code.

#ifndef ZX_AUTOCOMPAT_H
#define ZX_AUTOCOMPAT_H

#include "basictypes.h"

namespace zx { namespace autocompat {

// [rc4l] uzdoom@83789d1cf: missiles use a thing's negative ProjectilePassHeight under compat_missileclip, or sv_autocompat on a Doom-format Doom or Chex map.
bool MissileShouldClip();

// [rc4l] uzdoom@c2200d678: a sector's special after a Boom transfer from its model, carrying the model's secret under compat_transfersecret or sv_autocompat in Doom.
int TransferredSpecial(int target, int model);

// [rc4l] uzdoom@70ec7b64a: whether an actor at this height wraps to its ceiling under compat_emulatemikoportals.
bool MikoportalWraps(fixed_t z);

}} // namespace zx::autocompat

#endif // ZX_AUTOCOMPAT_H
