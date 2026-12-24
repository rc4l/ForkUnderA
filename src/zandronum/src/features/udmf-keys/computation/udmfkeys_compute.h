// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] What UZDoom's UDMF keys do to a spawned thing, a sector and a line crossing, kept apart from the engine.

#ifndef ZX_UDMFKEYS_COMPUTE_H
#define ZX_UDMFKEYS_COMPUTE_H

#include <algorithm>
#include <cstddef>
#include <vector>

namespace zx { namespace udmfkeys {

// [Doruk-Aksoy] A map thing's health once its UDMF factor is applied, whether it dies at spawn, and whether it keeps a start health of its own.
struct MapThingHealth
{
	int health;
	bool dies;
	bool ownStart;
};

// [Doruk-Aksoy] uzdoom@p_mobj.cpp: a positive factor scales the class's health (0.5 halves it), a negative one is the health itself, and 0 is a corpse.
MapThingHealth ComputeMapThingHealth(int classHealth, double factor);

// [Doruk-Aksoy] How a thing's UDMF gravity applies: a negative value is the gravity itself, a positive one scales the class's, and 0 floats it.
enum class GravityMode
{
	Absolute,
	Scale,
	Float,
};

GravityMode ComputeMapThingGravityMode(double gravity);

// [Doruk-Aksoy] A sector's frictionfactor, held to 0..1 as UZDoom holds it.
double ComputeUdmfFriction(double factor);

// [Doruk-Aksoy] A sector's movefactor, no less than 1/2048 so a thing can always move.
double ComputeUdmfMoveFactor(double factor);

// [Doruk-Aksoy] A line marked walking refuses a cross by anything off the ground, unless it stands on another thing.
bool ComputeWalkingCrossRefused(bool crossActivation, bool walkingLine, bool aboveFloor, bool onThing);

// [Doruk-Aksoy] A sector's UDMF colour slots in UZDoom's order, floor and ceiling being sector_t's own plane indices.
enum { kColorFloor, kColorCeiling, kColorWallTop, kColorWallBottom, kColorSprites, kColorSlots };

// [Doruk-Aksoy] A color_* or coloradd_* key's value as the sector holds it, alpha marking it set; a zeroed sector holds none.
unsigned ComputeUdmfColorKey(int value);

// [Doruk-Aksoy] The material colour a held slot multiplies by, 0xRRGGBB: white when unset.
unsigned ComputeSpecialColor(unsigned held);

// [Doruk-Aksoy] The colour a held slot adds, 0xRRGGBB: black when unset.
unsigned ComputeAdditiveColor(unsigned held);

// [Doruk-Aksoy] PalEntry::Modulate on color's rgb by 0xRRGGBB `by`, each channel scaled by by's out of 255, color's top byte kept.
unsigned ComputeModulateColor(unsigned color, unsigned by);

// [Doruk-Aksoy] A surface's material colours, 0xRRGGBB each: the top and bottom of its gradient (the same for none) and what it adds.
struct SurfaceColors
{
	unsigned top, bottom, add;
};

// [Doruk-Aksoy] Whether the colours change a texel at all, so a surface without them keeps an empty tint slot.
bool ComputeSurfaceColored(const SurfaceColors &c);

// [Doruk-Aksoy] The colours as the piece's tint slot carries them: the three colours as exact integers in rgb, and -1 in alpha for one colour or -2 for a gradient.
void ComputeSurfaceColorTint(const SurfaceColors &c, float tint[4]);

// [Doruk-Aksoy] How far down a wall's gradient a corner is, from its distance below the top plane and above the bottom one, as main.vp's gradientdist.z, which the scene vertex shader works out the same way.
float ComputeGradientFraction(float belowTop, float aboveBottom);

// [Doruk-Aksoy] main.fp's getTexel colours on texel rgba under a tint slot, line for line with the scene shader's fuaSurfaceColor: add, then multiply by the colour at fraction.
void ComputeSurfaceColorTexel(const float tint[4], float fraction, float rgba[4]);

// [Doruk-Aksoy] Values for the few keys a level sets, by sector or sidedef number, so the many without them carry nothing: one bit each once any is set.
template <class T> struct SparseTable
{
	std::vector<unsigned char> present;
	std::vector<int> keys;
	std::vector<T> values;
};

// [Doruk-Aksoy] The value held for key, NULL for none, which a table nothing was added to answers without a lookup.
template <class T> const T *ComputeSparseFind(const SparseTable<T> &t, int key)
{
	if (key < 0 || (size_t)(key >> 3) >= t.present.size() || (t.present[key >> 3] & (1u << (key & 7))) == 0) return NULL;
	const size_t at = (size_t)(std::lower_bound(t.keys.begin(), t.keys.end(), key) - t.keys.begin());
	return &t.values[at];
}

// [Doruk-Aksoy] The value held for a non-negative key, value-initialised the first time.
template <class T> T &ComputeSparseAdd(SparseTable<T> &t, int key)
{
	const size_t at = (size_t)(std::lower_bound(t.keys.begin(), t.keys.end(), key) - t.keys.begin());
	if (at < t.keys.size() && t.keys[at] == key) return t.values[at];
	if ((size_t)(key >> 3) >= t.present.size()) t.present.resize((size_t)(key >> 3) + 1, 0);
	t.present[key >> 3] |= (unsigned char)(1u << (key & 7));
	t.keys.insert(t.keys.begin() + at, key);
	return *t.values.insert(t.values.begin() + at, T());
}

template <class T> void ComputeSparseClear(SparseTable<T> &t)
{
	std::vector<unsigned char>().swap(t.present);
	std::vector<int>().swap(t.keys);
	std::vector<T>().swap(t.values);
}

// [Doruk-Aksoy] A sector's color_* and coloradd_* slots as ComputeUdmfColorKey holds them, 0 unset.
struct SectorColorKeys
{
	unsigned special[kColorSlots], additive[kColorSlots];
};

// [Doruk-Aksoy] uzdoom@a8e7a7c9c9f6cd372a32ff5cf45ca6b55b24a73d side_t::part's colour flags, by UZDoom's values.
enum { kPartNoGradient = 1, kPartFlipGradient = 2, kPartClampGradient = 4, kPartOwnColors = 8, kPartOwnAdd = 16 };

// [Doruk-Aksoy] One wall part's uppercolor_, lowercolor_ and coloradd_ keys as ComputeUdmfColorKey holds them (0 unset, black as UZDoom's zeroed PalEntry), with its kPart flags.
struct SidePartColorKeys
{
	unsigned color[2], add, flags;
};

// [Doruk-Aksoy] A sidedef's colour keys for its top, middle and bottom, in side_t's part order.
struct SideColorKeys
{
	SidePartColorKeys part[3];
};

// [Doruk-Aksoy] What a sidedef colour key sets: a colour, or one of the kPart flags.
enum { kSideKeyUpperColor, kSideKeyLowerColor, kSideKeyAdd, kSideKeyFlag };

// [Doruk-Aksoy] A UDMF sidedef key's kind, part (side_t's top, mid, bottom) and, for a flag, its kPart bit, if it is one of UZDoom's colour keys, any case.
bool ComputeSideColorKey(const char *key, int &kind, int &part, unsigned &flag);

// [Doruk-Aksoy] A colour key's value (an int) or a flag key's (0 or 1) into the part as UZDoom's parser sets it, a part colour turning own colours on as SetSpecialColor does.
void ComputeApplySideColorKey(SidePartColorKeys &k, int kind, unsigned flag, int value);

// [Doruk-Aksoy] A wall part's colours and whether its gradient spans only the part, from its front sector's held walltop, wallbottom and walls add slots and its own keys (NULL for none).
struct WallColors
{
	SurfaceColors colors;
	bool clamp;
};

// [Doruk-Aksoy] uzdoom@a8e7a7c9c9f6cd372a32ff5cf45ca6b55b24a73d GetSpecialColor, GetAdditiveColor and RenderTexturedWall's gradient, which a second colour UZDoom holds unset (alpha 0) turns off.
WallColors ComputeWallColors(const unsigned sectorColor[2], unsigned sectorAdd, const SidePartColorKeys *part);

// [Doruk-Aksoy] The planes a wall's gradient can run between.
enum { kFrontCeiling, kFrontFloor, kBackCeiling, kBackFloor, kGradientPlanes };

// [Doruk-Aksoy] uzdoom@a8e7a7c9c9f6cd372a32ff5cf45ca6b55b24a73d RenderTexturedWall's SetGradientPlanes for part (side_t's top, mid, bottom): the front sector's ceiling and floor, or clamped on a two-sided line, the part's own span.
void ComputeGradientPlanes(int part, bool clamped, int planes[2]);

// [Doruk-Aksoy] A plane as the glow shader takes it (a, b, 1/c, d) as its height at map x, y: x * out[0] + y * out[1] + out[2].
void ComputePlaneHeightTerms(const float glowPlane[4], float out[3]);

// [Doruk-Aksoy] A sidedef's light for one wall part once its UDMF light_<part> applies, and whether that light is absolute.
struct SidePartLight
{
	int light;
	bool absolute;
};

// [Doruk-Aksoy] uzdoom@p_sectors.cpp side_t::GetLightLevel: an absolute part's light stands alone, any other adds to the side's, and either one absolute makes the sum absolute.
SidePartLight ComputeSidePartLight(int sideLight, bool sideAbsolute, int partLight, bool partAbsolute);

}} // namespace zx::udmfkeys

#endif
