// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] sv_autocompat's rules and the two compat flags it reaches (uzdoom@83789d1cf, uzdoom@70ec7b64a, uzdoom@c2200d678).

#ifndef ZX_AUTOCOMPAT_COMPUTE_H
#define ZX_AUTOCOMPAT_COMPUTE_H

#include <cstdint>

namespace zx { namespace autocompat {

// [rc4l] Whether a missile clips against a thing's negative ProjectilePassHeight: compat_missileclip, or sv_autocompat on a Doom-format map in Doom or Chex.
bool ComputeMissileShouldClip(bool compatMissileClip, bool autocompat, bool doomOrChexGame, bool doomFormatMap);

// [rc4l] Whether Boom's special transfers carry the model's secret: compat_transfersecret or sv_autocompat, in Doom only.
bool ComputeTransfersSecret(bool compatTransferSecret, bool autocompat, bool doomGame);

// [rc4l] A sector's special after a transfer from its model: its own secret bit, the model's other bits, and the model's secret when secrets transfer.
int ComputeTransferredSpecial(int target, int model, int secretMask, bool transferSecret);

// [rc4l] The lowest height vanilla's 16.16 Z could hold, in 16.16 units.
constexpr int64_t kZUnderflow = -(int64_t(32768) * 65536);

// [rc4l] Whether an actor at a 16.16 height has fallen past vanilla's lowest Z and, under compat_emulatemikoportals, lands at its ceiling.
bool ComputeMikoportalWraps(int64_t z, bool emulateMikoportals);

}} // namespace zx::autocompat

#endif // ZX_AUTOCOMPAT_COMPUTE_H
