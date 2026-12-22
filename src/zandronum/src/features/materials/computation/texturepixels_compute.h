// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] What a texture's RGBA pixels say about it (GZDoom's averageColor, CheckTrans, SmoothEdges, FindHoles and global brightmap), for any renderer.

#ifndef ZX_TEXTUREPIXELS_COMPUTE_H
#define ZX_TEXTUREPIXELS_COMPUTE_H

#include <cstddef>
#include <cstdint>
#include <memory>
#include <unordered_set>
#include <vector>

#include "computation/bestcolor_compute.h"

namespace zx { namespace materials {

// [Doruk-Aksoy] The textures one decode-ahead window takes and the pictures it decodes for them, each picture once however many composites share it.
struct DecodeWindow
{
	std::unordered_set<const void *> held;
	size_t bytes = 0;    // [Doruk-Aksoy] the held pictures' bytes
	size_t count = 0;    // [Doruk-Aksoy] the textures taken
};

// [Doruk-Aksoy] Takes the next texture, whose copy reads the n pictures keys of sizes bytes, when the ones the window does not hold yet fit what budget leaves or the window is empty, appending those to added; false, taking nothing, otherwise.
bool ComputeDecodeWindowAdd(DecodeWindow &window, const void *const *keys, const size_t *sizes, size_t n, size_t budget, std::vector<const void *> &added);

// [Doruk-Aksoy] Whether FTexturePixels::CreateTexBuffer copies the texture's own true colours, which a translation not by luminance replaces with its paletted pixels.
bool ComputeReadsTrueColor(bool complex, int translation, bool luminance);

// [Doruk-Aksoy] Whether a translated picture keeps its own true colours where the translation changes nothing: GAMEINFO's fua_partialtranslations on, a picture not of the base palette.
bool ComputeUsesPartialTranslation(bool enabled, bool complex, bool basePalette, int translation);

// [Doruk-Aksoy] Whether a material's pixel copy may run beside others: an untranslated picture whose every part is decoded already, with no hires replacement.
bool ComputeCopiesBeside(int translation, bool decoded, bool hires);
// [Doruk-Aksoy] Which of count copies run on the pool: each that may (beside) and shares neither of its two textures (keys[2i], keys[2i+1]) with any copy before it, the rest after them in order.
std::vector<bool> ComputePooledCopies(const bool *beside, const void *const *keys, size_t count);

// [Doruk-Aksoy] Over `count` RGBA texels in place: where `translated` equals `flat` (the picture on the base palette) the texel becomes `own`, else `translated` scaled by own's brightness over flat's, with own's alpha.
void ComputePartialTranslation(const unsigned char *own, const unsigned char *flat, unsigned char *translated, int count);

// [Doruk-Aksoy] GAMEINFO's fua_translationpalette: its 256 colours (0xFFRRGGBB), laid out for the search, and the answers found so far.
struct ReferencePalette
{
	uint32_t colors[256];
	zx::palette::BestColorTable table;
	std::unique_ptr<zx::palette::BestColorCache> cache;
};

// [Doruk-Aksoy] `out` made from a palette lump's first 768 bytes, its cache empty.
void ComputeReferencePalette(const unsigned char *rgb, ReferencePalette &out);

// [Doruk-Aksoy] The entry of `ref` a colour matches as a paletted PNG's colours match the game palette (MakeRemap): an exact colour of 1-255 first, else the nearest of 1-254.
int ComputeReferenceEntry(const ReferencePalette &ref, int r, int g, int b);

// [Doruk-Aksoy] Which palette entries a translation's colours (`translated`, null for none) change from `base`'s, by RGB; entry 0, the clear one, never.
void ComputeChangedEntries(const uint32_t *translated, const uint32_t *base, bool changed[256]);

// [Doruk-Aksoy] fua_translationpalette: each `own` texel's entry in `ref` (ComputeReferenceEntry, 0 when clear), and where `changed` names it the texel takes `translated` at own's brightness over ref's, else stays own.
void ComputeReferenceTranslation(const unsigned char *own, unsigned char *out, int count, const ReferencePalette &ref, const uint32_t *translated, const bool *changed);

// [rc4l] The average colour of `count` RGBA texels as 0xFFRRGGBB, scaled so its brightest channel reaches `maxOut` when `scale`; white for no texels.
unsigned int ComputeAverageColor(const unsigned char *rgba, int count, bool scale, int maxOut);

// [rc4l] 1 when a picture has texels neither opaque nor clear, else 0; `trans` is what copying it already found, -1 when it does not know.
int ComputeTransparency(const unsigned char *rgba, int count, int trans);

// [rc4l] Give each clear texel beside an opaque one that neighbour's colour, still clear, so filtering blends no black in; true when the picture has clear texels.
bool ComputeSmoothEdges(unsigned char *rgba, int w, int h);

// [Doruk-Aksoy] GL's ProcessData: a texture that might have holes has its pixels smoothed and stays masked only when they show one, a canvas left alone.
bool ComputeTextureMasked(bool masked, bool hasCanvas, unsigned char *rgba, int w, int h);

// [rc4l] The bands of rows holding opaque texels (start, length), a gap under 16 rows merged into the band above; 0 when there is nothing to save or more than four bands.
int ComputeTextureBands(const unsigned char *rgba, int w, int h, int bands[5][2]);

// [rc4l] Which palette entries a COLORMAP keeps at full light in all 32 levels, a near-black entry never counting; `lit[i]` set for each, their count returned.
int ComputeFullbrightEntries(const unsigned char *colormap, const unsigned char *playpal, bool lit[256]);

}} // namespace zx::materials

#endif // ZX_TEXTUREPIXELS_COMPUTE_H
