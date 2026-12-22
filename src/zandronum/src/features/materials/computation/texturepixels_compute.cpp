// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/materials/computation/texturepixels_compute.h"
#include "features/truecolorfont/computation/truecolorfont_compute.h"

#include <string.h>
#include <cstddef>
#include <cstdint>
#include <unordered_set>
#include <vector>

namespace zx { namespace materials {

bool ComputeDecodeWindowAdd(DecodeWindow &window, const void *const *keys, const size_t *sizes, size_t n, size_t budget, std::vector<const void *> &added)
{
	std::vector<size_t> fresh;
	size_t bytes = 0;
	for (size_t i = 0; i < n; i++)
	{
		if (window.held.count(keys[i]) != 0) continue;
		bool repeat = false;
		for (size_t f : fresh) repeat = repeat || keys[f] == keys[i];
		if (repeat) continue;
		fresh.push_back(i);
		bytes += sizes[i];
	}
	const size_t left = window.bytes < budget ? budget - window.bytes : 0;
	if (window.count > 0 && bytes > left) return false;
	for (size_t f : fresh)
	{
		window.held.insert(keys[f]);
		added.push_back(keys[f]);
	}
	window.bytes += bytes;
	window.count++;
	return true;
}

bool ComputeReadsTrueColor(bool complex, int translation, bool luminance)
{
	return complex || luminance || translation <= 0;
}

bool ComputeCopiesBeside(int translation, bool decoded, bool hires)
{
	return translation == 0 && decoded && !hires;
}
std::vector<bool> ComputePooledCopies(const bool *beside, const void *const *keys, size_t count)
{
	std::vector<bool> pooled(count, false);
	std::unordered_set<const void *> seen;
	for (size_t i = 0; i < count; i++)
	{
		const void *a = keys[2 * i], *b = keys[2 * i + 1];
		pooled[i] = beside[i] && seen.count(a) == 0 && seen.count(b) == 0;
		seen.insert(a);
		seen.insert(b);
	}
	return pooled;
}

bool ComputeUsesPartialTranslation(bool enabled, bool complex, bool basePalette, int translation)
{
	return enabled && !complex && !basePalette && translation > 0;
}

// [Doruk-Aksoy] `out` becomes the translated colour `rgb` scaled by own's brightness over the matched entry's (`lumRef`, unscaled when 0), with own's alpha.
static void TakeTranslated(const unsigned char *own, const unsigned char *rgb, int lumRef, unsigned char *out)
{
	const int lumOwn = zx::truecolorfont::ComputeLuminance(own[0], own[1], own[2]);
	for (int c = 0; c < 3; c++)
	{
		const int v = lumRef > 0 ? (rgb[c] * lumOwn + lumRef / 2) / lumRef : rgb[c];
		out[c] = (unsigned char)(v < 255 ? v : 255);
	}
	out[3] = own[3];
}

void ComputePartialTranslation(const unsigned char *own, const unsigned char *flat, unsigned char *translated, int count)
{
	for (int i = 0; i < count; i++, own += 4, flat += 4, translated += 4)
	{
		const bool changed = translated[0] != flat[0] || translated[1] != flat[1] || translated[2] != flat[2];
		if (!changed || own[3] == 0)
		{
			memcpy(translated, own, 4);
			continue;
		}
		TakeTranslated(own, translated, zx::truecolorfont::ComputeLuminance(flat[0], flat[1], flat[2]), translated);
	}
}

void ComputeReferencePalette(const unsigned char *rgb, ReferencePalette &out)
{
	for (int i = 0; i < 256; i++, rgb += 3) out.colors[i] = 0xFF000000u | ((uint32_t)rgb[0] << 16) | ((uint32_t)rgb[1] << 8) | rgb[2];
	zx::palette::ComputeBestColorTable(out.colors, out.table);
	if (out.cache) out.cache->Clear();
	else out.cache.reset(new zx::palette::BestColorCache);
}

int ComputeReferenceEntry(const ReferencePalette &ref, int r, int g, int b)
{
	const uint32_t rgb = ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
	const int nearest = zx::palette::ComputeBestColorCached(*ref.cache, ref.table, r, g, b, 1, 255);
	return ((ref.colors[nearest] & 0xFFFFFF) != rgb && (ref.colors[255] & 0xFFFFFF) == rgb) ? 255 : nearest;
}

void ComputeChangedEntries(const uint32_t *translated, const uint32_t *base, bool changed[256])
{
	for (int i = 0; i < 256; i++)
		changed[i] = translated != nullptr && i != 0 && ((translated[i] ^ base[i]) & 0xFFFFFF) != 0;
}

void ComputeReferenceTranslation(const unsigned char *own, unsigned char *out, int count, const ReferencePalette &ref, const uint32_t *translated, const bool *changed)
{
	for (int i = 0; i < count; i++, own += 4, out += 4)
	{
		const int entry = own[3] == 0 ? 0 : ComputeReferenceEntry(ref, own[0], own[1], own[2]);
		if (!changed[entry])
		{
			memcpy(out, own, 4);
			continue;
		}
		const unsigned char rgb[3] = { (unsigned char)(translated[entry] >> 16), (unsigned char)(translated[entry] >> 8), (unsigned char)translated[entry] };
		const uint32_t match = ref.colors[entry];
		TakeTranslated(own, rgb, zx::truecolorfont::ComputeLuminance((match >> 16) & 0xFF, (match >> 8) & 0xFF, match & 0xFF), out);
	}
}

unsigned int ComputeAverageColor(const unsigned char *rgba, int count, bool scale, int maxOut)
{
	if (count == 0) return 0xFFFFFFFFu;
	unsigned int r = 0, g = 0, b = 0;
	for (int i = 0; i < count; i++)
	{
		r += rgba[i * 4];
		g += rgba[i * 4 + 1];
		b += rgba[i * 4 + 2];
	}
	r /= count;
	g /= count;
	b /= count;
	unsigned int maxv = r > g ? r : g;
	if (b > maxv) maxv = b;
	if (maxv && scale)
	{
		r = (unsigned int)((long long)r * maxOut / maxv);
		g = (unsigned int)((long long)g * maxOut / maxv);
		b = (unsigned int)((long long)b * maxOut / maxv);
	}
	return 0xFF000000u | (r << 16) | (g << 8) | b;
}

int ComputeTransparency(const unsigned char *rgba, int count, int trans)
{
	if (trans != -1) return trans;
	for (int i = 0; i < count; i++)
	{
		const unsigned char alpha = rgba[i * 4 + 3];
		if (alpha != 0xff && alpha != 0) return 1;
	}
	return 0;
}

// [rc4l] The alpha byte and the colour bytes of one RGBA texel as a 32-bit word, as GZDoom's macros read them.
#ifdef WORDS_BIGENDIAN
#define MSB 0
#define SOME_MASK 0xffffff00
#else
#define MSB 3
#define SOME_MASK 0x00ffffff
#endif

#define CHKPIX(ofs) (l1[(ofs)*4+MSB]==255 ? (( ((unsigned int*)l1)[0] = ((unsigned int*)l1)[ofs]&SOME_MASK), trans=true ) : false)

bool ComputeSmoothEdges(unsigned char *rgba, int w, int h)
{
	if (h <= 1 || w <= 1) return false;
	// [rc4l] A picture with only clear texels still counts as having them.
	bool trans = rgba[MSB] == 0;
	unsigned char *l1 = rgba;
	int x, y;

	if (l1[MSB]==0 && !CHKPIX(1)) CHKPIX(w);
	l1+=4;
	for(x=1;x<w-1;x++, l1+=4)
	{
		if (l1[MSB]==0 &&  !CHKPIX(-1) && !CHKPIX(1)) CHKPIX(w);
	}
	if (l1[MSB]==0 && !CHKPIX(-1)) CHKPIX(w);
	l1+=4;

	for(y=1;y<h-1;y++)
	{
		if (l1[MSB]==0 && !CHKPIX(-w) && !CHKPIX(1)) CHKPIX(w);
		l1+=4;
		for(x=1;x<w-1;x++, l1+=4)
		{
			// [rc4l] uzdoom@e29fce695: the diagonal neighbours count too, or an upscaled texture keeps a clear texel whose only opaque neighbours are diagonal.
			if (l1[MSB]==0 &&  !CHKPIX(-w) && !CHKPIX(-1) && !CHKPIX(1) && !CHKPIX(-w-1) && !CHKPIX(-w+1) && !CHKPIX(w-1) && !CHKPIX(w+1)) CHKPIX(w);
		}
		if (l1[MSB]==0 && !CHKPIX(-w) && !CHKPIX(-1)) CHKPIX(w);
		l1+=4;
	}

	if (l1[MSB]==0 && !CHKPIX(-w)) CHKPIX(1);
	l1+=4;
	for(x=1;x<w-1;x++, l1+=4)
	{
		if (l1[MSB]==0 &&  !CHKPIX(-w) && !CHKPIX(-1)) CHKPIX(1);
	}
	if (l1[MSB]==0 && !CHKPIX(-w)) CHKPIX(-1);

	return trans;
}

#undef CHKPIX
#undef MSB
#undef SOME_MASK

bool ComputeTextureMasked(bool masked, bool hasCanvas, unsigned char *rgba, int w, int h)
{
	return (masked && !hasCanvas) ? ComputeSmoothEdges(rgba, w, h) : masked;
}

int ComputeTextureBands(const unsigned char *rgba, int w, int h, int bands[5][2])
{
	int count = 0;
	int start = -1, len = 0;
	for (int y = 0; y < h; y++)
	{
		const unsigned char *alpha = rgba + w * y * 4 + 3;
		int x;
		for (x = 0; x < w; x++, alpha += 4)
		{
			if (*alpha != 0) break;
		}
		if (x != w)
		{
			if (start == -1)
			{
				start = y;
				// [rc4l] A gap of under 16 rows joins the band above it.
				if (count && y <= bands[count - 1][0] + bands[count - 1][1] + 16)
				{
					count--;
					start = bands[count][0];
					len = y - start;
				}
				if (count == 4) return 0;
			}
			len++;
		}
		else if (start != -1)
		{
			if (len == 1) len = 2;
			bands[count][0] = start;
			bands[count][1] = len;
			count++;
			start = -1;
			len = 0;
		}
	}
	if (start != -1)
	{
		bands[count][0] = start;
		bands[count][1] = len;
		count++;
	}
	// [rc4l] One band over the whole picture saves nothing.
	if (start == 0 && len == h) return 0;
	return count;
}

int ComputeFullbrightEntries(const unsigned char *colormap, const unsigned char *playpal, bool lit[256])
{
	int count = 0;
	for (int i = 0; i < 256; i++)
	{
		// [rc4l] The palette test should be for 0, but that gives false positives with Heretic and Hexen.
		bool on = !(playpal[3 * i] < 10 && playpal[3 * i + 1] < 10 && playpal[3 * i + 2] < 10);
		for (int j = 0; j < 32 && on; j++) on = colormap[i + j * 256] == i;
		lit[i] = on;
		if (on) count++;
	}
	return count;
}

}} // namespace zx::materials
