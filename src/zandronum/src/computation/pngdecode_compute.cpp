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

}} // namespace zx::png
