// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] What UZDoom's UDMF keys do to a spawned thing, a sector and a line crossing, kept apart from the engine.

#ifndef ZX_UDMFKEYS_COMPUTE_H
#define ZX_UDMFKEYS_COMPUTE_H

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
