// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "computation/bestcolor_compute.h"

#include <climits>

#if defined(__SSE2__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2)
#include <emmintrin.h>
#define ZX_BESTCOLOR_SSE2 1
#endif

namespace zx { namespace palette {

namespace {

// [Doruk-Aksoy] Further than any two colours are apart, as BestColor starts its search.
const int kFarther = 257 * 257 + 257 * 257 + 257 * 257;

// [Doruk-Aksoy] One colour of the search tried against the best so far, an equal distance keeping the earlier colour.
inline void TryColor(int color, int x, int y, int z, int &best, int &bestdist)
{
	const int dist = x * x + y * y + z * z;
	if (dist < bestdist)
	{
		bestdist = dist;
		best = color;
	}
}

// [Doruk-Aksoy] The search one colour at a time over a palette's table.
int SearchTableOneByOne(const BestColorTable &table, int r, int g, int b, int first, int num)
{
	int best = first, bestdist = kFarther;
	for (int color = first; color < num; color++)
	{
		TryColor(color, r - table.rg[2 * color], g - table.rg[2 * color + 1], b - table.b0[2 * color], best, bestdist);
	}
	return best;
}

} // namespace

int ComputeBestColor(const uint32_t *pal, int r, int g, int b, int first, int num)
{
	int bestcolor = first;
	int bestdist = kFarther;
	for (int color = first; color < num; color++)
	{
		const int x = r - int((pal[color] >> 16) & 0xff);
		const int y = g - int((pal[color] >> 8) & 0xff);
		const int z = b - int(pal[color] & 0xff);
		const int dist = x * x + y * y + z * z;
		if (dist < bestdist)
		{
			if (dist == 0)
				return color;
			bestdist = dist;
			bestcolor = color;
		}
	}
	return bestcolor;
}

void ComputeBestColorTable(const uint32_t *pal, BestColorTable &out)
{
	for (int i = 0; i < 256; i++)
	{
		out.rg[2 * i] = int16_t((pal[i] >> 16) & 0xff);
		out.rg[2 * i + 1] = int16_t((pal[i] >> 8) & 0xff);
		out.b0[2 * i] = int16_t(pal[i] & 0xff);
		out.b0[2 * i + 1] = 0;
	}
}

int ComputeBestColorFromTable(const BestColorTable &table, int r, int g, int b, int first, int num)
{
#ifdef ZX_BESTCOLOR_SSE2
	// [Doruk-Aksoy] A component outside 0-255 could overflow the 16-bit differences, so it is searched one colour at a time.
	if ((unsigned)r > 255u || (unsigned)g > 255u || (unsigned)b > 255u)
		return SearchTableOneByOne(table, r, g, b, first, num);

	int best = first, bestdist = kFarther;
	int color = first;
	for (; color < num && (color & 3) != 0; color++)
	{
		TryColor(color, r - table.rg[2 * color], g - table.rg[2 * color + 1], b - table.b0[2 * color], best, bestdist);
	}
	const int blocksEnd = num & ~3;
	if (color < blocksEnd)
	{
		// [Doruk-Aksoy] Each lane keeps the nearest of its own colours, the earlier on a tie, and their indices.
		const __m128i wantRG = _mm_set1_epi32((g << 16) | r);
		const __m128i wantB = _mm_set1_epi32(b);
		__m128i nearest = _mm_set1_epi32(INT_MAX);
		__m128i nearestAt = _mm_setzero_si128();
		__m128i at = _mm_setr_epi32(color, color + 1, color + 2, color + 3);
		const __m128i four = _mm_set1_epi32(4);
		for (; color < blocksEnd; color += 4)
		{
			const __m128i drg = _mm_sub_epi16(wantRG, _mm_load_si128((const __m128i *)(table.rg + 2 * color)));
			const __m128i db = _mm_sub_epi16(wantB, _mm_load_si128((const __m128i *)(table.b0 + 2 * color)));
			const __m128i dist = _mm_add_epi32(_mm_madd_epi16(drg, drg), _mm_madd_epi16(db, db));
			const __m128i closer = _mm_cmplt_epi32(dist, nearest);
			nearest = _mm_or_si128(_mm_and_si128(closer, dist), _mm_andnot_si128(closer, nearest));
			nearestAt = _mm_or_si128(_mm_and_si128(closer, at), _mm_andnot_si128(closer, nearestAt));
			at = _mm_add_epi32(at, four);
		}
		alignas(16) int32_t laneDist[4], laneAt[4];
		_mm_store_si128((__m128i *)laneDist, nearest);
		_mm_store_si128((__m128i *)laneAt, nearestAt);
		int blockBest = laneAt[0], blockDist = laneDist[0];
		for (int lane = 1; lane < 4; lane++)
		{
			if (laneDist[lane] < blockDist || (laneDist[lane] == blockDist && laneAt[lane] < blockBest))
			{
				blockDist = laneDist[lane];
				blockBest = laneAt[lane];
			}
		}
		if (blockDist < bestdist)
		{
			bestdist = blockDist;
			best = blockBest;
		}
	}
	for (; color < num; color++)
	{
		TryColor(color, r - table.rg[2 * color], g - table.rg[2 * color + 1], b - table.b0[2 * color], best, bestdist);
	}
	return best;
#else
	return SearchTableOneByOne(table, r, g, b, first, num);
#endif
}

BestColorCache::BestColorCache()
{
	Clear();
}

void BestColorCache::Clear()
{
	for (std::atomic<uint64_t> &slot : slots) slot.store(0, std::memory_order_relaxed);
}

int ComputeBestColorCached(BestColorCache &cache, const BestColorTable &table, int r, int g, int b, int first, int num)
{
	if ((unsigned)r > 255u || (unsigned)g > 255u || (unsigned)b > 255u)
		return ComputeBestColorFromTable(table, r, g, b, first, num);
	// [Doruk-Aksoy] A slot holds a set bit, the colour and the index, so an empty slot (0) never matches a colour.
	const uint32_t rgb = (uint32_t(r) << 16) | (uint32_t(g) << 8) | uint32_t(b);
	const uint64_t tag = (uint64_t(1) << 40) | (uint64_t(rgb) << 8);
	std::atomic<uint64_t> &slot = cache.slots[(rgb * 2654435761u) >> 16];
	const uint64_t held = slot.load(std::memory_order_relaxed);
	if ((held & ~uint64_t(0xff)) == tag)
		return int(held & 0xff);
	const int best = ComputeBestColorFromTable(table, r, g, b, first, num);
	if (best >= 0 && best <= 255)
		slot.store(tag | uint64_t(best), std::memory_order_relaxed);
	return best;
}

}} // namespace zx::palette
