// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/image-formats/computation/anm_compute.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace zx { namespace imageformats {

namespace {

// [Doruk-Aksoy] animlib's layout: a 128-byte header and 128 bytes of padding, 256 BGRx palette entries, the page table, and 64K pages from 0xB00.
const size_t kHeader = 256;
const size_t kPageTable = kHeader + 256 * 4;
const size_t kLpDescriptor = 6;
const size_t kPages = 0xB00;
const size_t kPageSize = 0x10000;
const size_t kImageBuffer = 0x10000;

unsigned Short(const uint8_t *p)
{
	return unsigned(p[0]) | (unsigned(p[1]) << 8);
}

uint32_t Long(const uint8_t *p)
{
	return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}

// [Doruk-Aksoy] animlib's decodeframe (Jari Komppa's RunSkipDump decoder): short and long copies, runs and skips until the stop sign, stopping as well at either buffer's end.
void DecodeFrame(const uint8_t *src, size_t size, uint8_t *dst)
{
	// [Doruk-Aksoy] Each op starts below the buffer's end, as the loop checks, so room is never negative.
	size_t s = 0, d = 0;
	auto fill = [&](uint8_t color, size_t count) {
		const size_t room = kImageBuffer - d;
		memset(dst + d, color, count < room ? count : room);
		d += count;
	};
	auto copy = [&](size_t count) {
		const size_t room = kImageBuffer - d;
		const size_t have = size - s;
		size_t n = count < room ? count : room;
		if (n > have) n = have;
		memcpy(dst + d, src + s, n);
		d += count;
		s += count;
	};
	while (s < size && d < kImageBuffer)
	{
		unsigned count = src[s++];
		if (count == 0)
		{
			if (s + 2 > size) return;
			const uint8_t color = src[s + 1];
			count = src[s];
			s += 2;
			fill(color, count);
			continue;
		}
		if ((count & 0x80) == 0)
		{
			copy(count);
			continue;
		}
		if ((count &= 0x7F) > 0)
		{
			d += count;
			continue;
		}
		if (s + 2 > size) return;
		unsigned big = Short(src + s);
		s += 2;
		if (big == 0) return;
		if ((big & 0x8000) == 0)
		{
			d += big;
			continue;
		}
		big &= 0x7FFF;
		if (big & 0x4000)
		{
			if (s >= size) return;
			const uint8_t color = src[s++];
			fill(color, big & 0x3FFF);
			continue;
		}
		copy(big);
	}
}

} // namespace

bool ComputeIsAnm(const uint8_t *data, size_t size)
{
	if (size < kPageTable || memcmp(data, "LPF ", 4) != 0) return false;
	const size_t lps = Short(data + 6);
	if (kPageTable + lps * kLpDescriptor > size) return false;
	return int32_t(Long(data + 8)) > 0;
}

bool ComputeAnmFirstFrame(const uint8_t *data, size_t size, uint8_t pixels[kAnmWidth * kAnmHeight], uint8_t palette[768])
{
	memset(pixels, 0, kAnmWidth * kAnmHeight);
	memset(palette, 0, 768);
	if (!ComputeIsAnm(data, size)) return false;

	for (int i = 0; i < 256; i++)
	{
		palette[i * 3] = data[kHeader + i * 4 + 2];
		palette[i * 3 + 1] = data[kHeader + i * 4 + 1];
		palette[i * 3 + 2] = data[kHeader + i * 4];
	}

	// [Doruk-Aksoy] animlib draws record 0 alone for frame 1, from the first large page holding it, onto a cleared buffer.
	const size_t lps = Short(data + 6);
	size_t page = lps;
	for (size_t i = 0; i < lps; i++)
	{
		const uint8_t *lp = data + kPageTable + i * kLpDescriptor;
		if (Short(lp) == 0 && Short(lp + 2) > 0)
		{
			page = i;
			break;
		}
	}
	if (page == lps) return true;
	const uint8_t *lp = data + kPageTable + page * kLpDescriptor;
	const size_t records = Short(lp + 2);
	if (Short(lp + 4) == 0) return true;

	const size_t sizes = kPages + page * kPageSize + kLpDescriptor + 2;
	size_t frame = sizes + records * 2 + 4;
	if (frame > size) return true;
	if (data[frame - 3] != 0)
	{
		const size_t skip = Short(data + frame - 2);
		frame += skip + (skip & 1);
		if (frame > size) return true;
	}
	std::vector<uint8_t> image(kImageBuffer, 0);
	DecodeFrame(data + frame, size - frame, image.data());
	memcpy(pixels, image.data(), kAnmWidth * kAnmHeight);
	return true;
}

}} // namespace zx::imageformats
