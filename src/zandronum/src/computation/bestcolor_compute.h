// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The palette colour nearest an RGB colour, as BestColor finds it, and the same answer four colours at a time from a table made once per palette.

#ifndef ZX_BESTCOLOR_COMPUTE_H
#define ZX_BESTCOLOR_COMPUTE_H

#include <atomic>
#include <cstdint>

namespace zx { namespace palette {

// [Doruk-Aksoy] A palette's 256 colours laid out for the four-at-a-time search: each colour's red and green side by side, and its blue beside a zero.
struct BestColorTable
{
	alignas(16) int16_t rg[512];
	alignas(16) int16_t b0[512];
};

// [Doruk-Aksoy] The lowest index in [first, num) of the colours of pal (0xAARRGGBB values) nearest r, g, b by squared distance, or first when the range is empty.
int ComputeBestColor(const uint32_t *pal, int r, int g, int b, int first, int num);

// [Doruk-Aksoy] Lays pal's 256 colours out as the four-at-a-time search reads them.
void ComputeBestColorTable(const uint32_t *pal, BestColorTable &out);

// [Doruk-Aksoy] ComputeBestColor's answer from a palette's table, four colours at a time where the CPU has SSE2 and r, g, b are each 0-255.
int ComputeBestColorFromTable(const BestColorTable &table, int r, int g, int b, int first, int num);

// [Doruk-Aksoy] Answers already found for one palette and range, each slot one colour and its index in a single atomic word, so any thread reads a whole answer or none.
struct BestColorCache
{
	static const int kSlots = 1 << 16;
	std::atomic<uint64_t> slots[kSlots];
	BestColorCache();
	// [Doruk-Aksoy] Forgets every answer, for a new palette.
	void Clear();
};

// [Doruk-Aksoy] ComputeBestColorFromTable's answer over [first, num), taken from cache when this colour was asked for before and kept there otherwise.
int ComputeBestColorCached(BestColorCache &cache, const BestColorTable &table, int r, int g, int b, int first, int num);

}} // namespace zx::palette

#endif // ZX_BESTCOLOR_COMPUTE_H
