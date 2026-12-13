// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
// [rc4l] A wad's COMPLVL lump and MBF21's reserved line flag, decided without the engine as UZDoom decides them.
#ifndef ZX_MBF21_COMPLVL_COMPUTE_H
#define ZX_MBF21_COMPLVL_COMPUTE_H

#include <cstddef>
#include <cstdint>

namespace zx { namespace mbf21 {

// [rc4l] The compatibility level a COMPLVL lump names.
enum class Complevel { None, Vanilla, Boom, Mbf, Mbf21 };

// [rc4l] The level a COMPLVL lump names, any case, with whitespace around it stripped as UZDoom reads it (uzdoom@a241ab97f8).
Complevel ComputeComplevel(const char *data, size_t length);

// [Doruk-Aksoy] Whether an ID24 GAMECONF lump names an MBF21 executable ("mbf21", "mbf21ex" or "id24"), as Legacy of Rust's does.
bool ComputeGameconfMbf21(const char *data, size_t length);

// [rc4l] Doom-format line bit 11, which the Doom translator passes on as this internal bit for the reserved-flag rule.
constexpr uint32_t kReservedLineFlag = 0x0800;

// [rc4l] The vanilla line flags (blocking through mapped), all a reserved-flag line keeps under comp_reservedlineflag.
constexpr uint32_t kVanillaLineFlags = 0x01ff;

// [rc4l] A translated line's flags: with comp_reservedlineflag on, the reserved bit leaves only the vanilla flags; the bit itself never stays.
uint32_t ComputeReservedLineFlags(uint32_t flags, bool compReservedLineFlag);

}} // namespace zx::mbf21

#endif // ZX_MBF21_COMPLVL_COMPUTE_H
