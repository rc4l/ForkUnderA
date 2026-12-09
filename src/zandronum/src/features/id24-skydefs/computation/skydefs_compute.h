// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] ID24's SKYDEFS lump read into skies and flat mappings, the PSX fire a fire sky runs, and how one sky layer draws.
#ifndef ZX_SKYDEFS_COMPUTE_H
#define ZX_SKYDEFS_COMPUTE_H

#include <cstdint>
#include <string>
#include <vector>

namespace zx { namespace skydefs {

// [Doruk-Aksoy] A sky's type as the lump numbers it.
enum SkyType { kSkyNormal = 0, kSkyFire = 1, kSkyWithForeground = 2 };

// [Doruk-Aksoy] One textured layer: its texture, the texel row at the horizon, its scroll in texels a second and how wide and tall a texel is.
struct SkyLayerDef
{
	std::string name;
	double mid = 100, scrollx = 0, scrolly = 0, scalex = 1, scaley = 1;
};

// [Doruk-Aksoy] One sky entry, with a fire sky's palette (from the index it decays to up to the one it starts at) and step time, and a foreground sky's top layer.
struct SkyDef
{
	int type = kSkyNormal;
	SkyLayerDef background;
	std::vector<int> firePalette;
	double fireUpdateTime = 0;
	SkyLayerDef foreground;
};

// [Doruk-Aksoy] A flat drawn as the named sky texture.
struct FlatMapDef
{
	std::string flat, sky;
};

struct SkyDefs
{
	std::vector<SkyDef> skies;
	std::vector<FlatMapDef> flatMaps;
};

// [Doruk-Aksoy] Reads a SKYDEFS lump; false with error naming the first thing the spec calls an error condition, out then empty.
bool ComputeSkyDefsRead(const std::string &text, SkyDefs &out, std::string &error);

// [Doruk-Aksoy] A fire sky's cells, row-major, each an index into its palette, and the random state its spread draws from.
struct FireState
{
	int width = 0, height = 0;
	std::vector<uint8_t> cells;
	uint32_t seed = 1;
};

// [Doruk-Aksoy] How many tics apart a fire steps for updatetime seconds, as Woof truncates it, at least one.
int ComputeFireUpdateTics(double seconds, int ticRate);

// [Doruk-Aksoy] Cleared, its bottom row lit at the palette's last index, and the spec's 64 steps run.
void ComputeFireInit(FireState &fire, int width, int height, int paletteSize);

// [Doruk-Aksoy] One step of the PSX fire (fabiensanglard.net/doom_fire_psx): each cell spreads up into the row above, decaying at random.
void ComputeFireStep(FireState &fire);

// [Doruk-Aksoy] The steps due when the level's clock reads now, next the clock a step is due at, a clock gone back starting over, at most cap at once.
int ComputeFireStepsDue(int now, int &next, int updateTics, int cap);

// [Doruk-Aksoy] The fire's pixels as palette indices, column by column as a texture holds them.
void ComputeFirePixels(const FireState &fire, const std::vector<int> &palette, uint8_t *columns);

// [Doruk-Aksoy] How a layer draws ms into the level: turned xOffset degrees, raised yRaise texels of a texh-high texture, u and v multiplied by uScale and vScale, v wrapping while it scrolls.
struct SkyLayerDraw
{
	float xOffset, yRaise, uScale, vScale;
	bool wrapV;
};
SkyLayerDraw ComputeSkyLayerDraw(const SkyLayerDef &layer, long ms, int texh);

}} // namespace zx::skydefs

#endif // ZX_SKYDEFS_COMPUTE_H
