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

// [Doruk-Aksoy] Whether the textures load a PNG of this IHDR bit depth and colour type: 1, 2, 4 or 8 bits of grey, RGB, palette and their alpha forms, and 16 bits of all but the palette, as UZDoom does.
bool ComputePngFormatSupported(int bitdepth, int colortype);

// [Doruk-Aksoy] The bytes one unfiltered pixel takes in the IDAT rows, two per sample at 16 bits, the PNG filters' step.
int ComputePngBytesPerPixel(int bitdepth, int colortype);

// [Doruk-Aksoy] A 16-bit grey or RGB PNG's tRNS key, one big-endian sample per channel; false when the chunk is too short or the colour type has none.
bool ComputePngTransparentKey16(const uint8_t *trns, size_t len, int colortype, uint16_t key[3]);

// [Doruk-Aksoy] 16-bit PNG rows, unfiltered and row-packed, as 8-bit RGBA: each sample's high byte and a pixel matching the tRNS key at full depth clear, as stb_image loads them for UZDoom.
void ComputePng16ToRgba8(const uint8_t *rows, int width, int height, int colortype, const uint16_t *key, uint8_t *rgba);

}} // namespace zx::png

#endif // ZX_PNGDECODE_COMPUTE_H
