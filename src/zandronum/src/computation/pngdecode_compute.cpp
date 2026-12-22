// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "computation/pngdecode_compute.h"

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace zx { namespace png {

namespace {

// [Doruk-Aksoy] The PNG signature and IHDR chunk before the first chunk the palette reads.
const size_t kFirstChunk = 33;

uint32_t BigEndian(const uint8_t *p)
{
	return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | uint32_t(p[3]);
}

} // namespace

bool ComputePngTrueColorPalette(const uint8_t *data, size_t size, PngColor palette[256])
{
	for (int i = 0; i < 256; i++) palette[i] = { uint8_t(i), uint8_t(i), uint8_t(i), 255 };
	bool translucent = false;
	for (size_t at = kFirstChunk; at + 8 <= size;)
	{
		const size_t len = BigEndian(data + at);
		const uint8_t *id = data + at + 4;
		if (memcmp(id, "IDAT", 4) == 0 || memcmp(id, "IEND", 4) == 0) break;
		const uint8_t *body = data + at + 8;
		const size_t have = size - (at + 8) < len ? size - (at + 8) : len;
		if (memcmp(id, "PLTE", 4) == 0)
		{
			for (size_t i = 0; i < 256 && i * 3 + 3 <= have; i++)
			{
				palette[i].r = body[i * 3];
				palette[i].g = body[i * 3 + 1];
				palette[i].b = body[i * 3 + 2];
			}
		}
		else if (memcmp(id, "tRNS", 4) == 0)
		{
			for (size_t i = 0; i < 256 && i < have; i++)
			{
				palette[i].a = body[i];
				if (body[i] != 0 && body[i] != 255) translucent = true;
			}
		}
		if (len > size - (at + 8)) break;
		at += 8 + len + 4;
	}
	return translucent;
}

bool ComputePngFormatSupported(int bitdepth, int colortype)
{
	if (colortype < 0 || colortype > 6 || !((1 << colortype) & 0x5D)) return false;
	if (bitdepth == 16) return colortype != 3;
	return bitdepth == 1 || bitdepth == 2 || bitdepth == 4 || bitdepth == 8;
}

int ComputePngBytesPerPixel(int bitdepth, int colortype)
{
	const int channels = colortype == 2 ? 3 : colortype == 4 ? 2 : colortype == 6 ? 4 : 1;
	return bitdepth == 16 ? channels * 2 : channels;
}

bool ComputePngTransparentKey16(const uint8_t *trns, size_t len, int colortype, uint16_t key[3])
{
	const size_t need = colortype == 0 ? 2 : colortype == 2 ? 6 : 0;
	if (need == 0 || len < need) return false;
	for (size_t i = 0; i < need / 2; i++) key[i] = uint16_t((trns[i * 2] << 8) | trns[i * 2 + 1]);
	return true;
}

void ComputePng16ToRgba8(const uint8_t *rows, int width, int height, int colortype, const uint16_t *key, uint8_t *rgba)
{
	const int channels = ComputePngBytesPerPixel(16, colortype) / 2;
	const size_t count = size_t(width) * size_t(height);
	for (size_t i = 0; i < count; i++, rows += channels * 2, rgba += 4)
	{
		uint16_t s[4];
		for (int c = 0; c < channels; c++) s[c] = uint16_t((rows[c * 2] << 8) | rows[c * 2 + 1]);
		const bool grey = channels <= 2;
		rgba[0] = uint8_t(s[0] >> 8);
		rgba[1] = uint8_t((grey ? s[0] : s[1]) >> 8);
		rgba[2] = uint8_t((grey ? s[0] : s[2]) >> 8);
		if (channels == 2 || channels == 4) rgba[3] = uint8_t(s[channels - 1] >> 8);
		else if (key == nullptr) rgba[3] = 255;
		else rgba[3] = (s[0] == key[0] && (grey || (s[1] == key[1] && s[2] == key[2]))) ? 0 : 255;
	}
}

}} // namespace zx::png
