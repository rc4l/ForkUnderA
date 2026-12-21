// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Deluxe Paint Animation (.ANM, "LPF ") files as a 320x200 picture of their first frame, UZDoom's anmtexture.cpp over animlib (uzdoom@a8e7a7c9c9), every read and write kept inside its buffer.

#ifndef ZX_ANM_COMPUTE_H
#define ZX_ANM_COMPUTE_H

#include <cstddef>
#include <cstdint>

namespace zx { namespace imageformats {

const int kAnmWidth = 320;
const int kAnmHeight = 200;

// [Doruk-Aksoy] Whether the file is an ANM animlib loads: the "LPF " id, room for its header, palette and page table, and at least one record.
bool ComputeIsAnm(const uint8_t *data, size_t size);

// [Doruk-Aksoy] The first frame's palette indices and its 8-bit RGB palette; false, with both zeroed, when the file is no ANM.
bool ComputeAnmFirstFrame(const uint8_t *data, size_t size, uint8_t pixels[kAnmWidth * kAnmHeight], uint8_t palette[768]);

}} // namespace zx::imageformats

#endif // ZX_ANM_COMPUTE_H
