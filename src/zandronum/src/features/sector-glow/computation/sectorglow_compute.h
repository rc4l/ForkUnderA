// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] UZDoom's sector glow: a floor's or ceiling's own glow colour and height over its flat's GLDEFS glow, and how ACS, the specials and UDMF give one.

#ifndef ZX_SECTORGLOW_COMPUTE_H
#define ZX_SECTORGLOW_COMPUTE_H

namespace zx { namespace sectorglow {

// [Doruk-Aksoy] A plane's glow colour 0 takes its flat's GLDEFS glow, this one none whatever the flat; anything else is that rgb (0x00RRGGBB).
const unsigned kGlowFromFlat = 0;
const unsigned kGlowOff = 0xFFFFFFFFu;

struct Glow
{
	float r, g, b;		// 0 to 1
	float height;
	bool on;
};

// [Doruk-Aksoy] A flat's own GLDEFS glow: whether it glows, its colour (0 to 1) and height.
struct FlatGlow
{
	bool glows;
	float color[3];
	float height;
};

// [Doruk-Aksoy] Whether two flat glows light alike.
bool ComputeSameFlatGlow(const FlatGlow &a, const FlatGlow &b);

// [Doruk-Aksoy] One plane's glow, UZDoom's GetWallGlow for it: the flat's GLDEFS glow unless overridden, an override glowing while its height is above 0;
// each plane on its own, where UZDoom lets a floor override with no height drop the ceiling's glow too.
Glow ComputePlaneGlow(unsigned color, float height, bool flatGlows, const float flatColor[3], float flatHeight);

// [Doruk-Aksoy] ACS SetSectorGlow's colour: a red of -1 turns the glow off, else the bytes, so black is 0 and falls back to the flat's as in UZDoom.
unsigned ComputeAcsGlowColor(int r, int g, int b);

// [Doruk-Aksoy] Sector_SetFloorGlow's and Sector_SetCeilingGlow's colour: a negative height turns the glow off.
unsigned ComputeSpecialGlowColor(int height, int r, int g, int b);

}} // namespace zx::sectorglow

#endif
