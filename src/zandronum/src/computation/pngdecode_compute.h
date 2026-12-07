// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] What a PNG's chunks before its pixels say, read from the whole file in memory, so a picture can be decoded on any thread.

#ifndef ZX_PNGDECODE_COMPUTE_H
#define ZX_PNGDECODE_COMPUTE_H

#include <cstddef>
#include <cstdint>

namespace zx { namespace png {

struct PngColor
{
	uint8_t r, g, b, a;
};

// [Doruk-Aksoy] FPNGTexture::CopyTrueColorPixels' palette: grey by default, then PLTE's colours and tRNS's alphas from the chunks before the first IDAT; returns true when an alpha is neither 0 nor 255.
bool ComputePngTrueColorPalette(const uint8_t *data, size_t size, PngColor palette[256]);

}} // namespace zx::png

#endif // ZX_PNGDECODE_COMPUTE_H
