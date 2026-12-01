// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] features/sector-glow's engine half: a plane's glow as every renderer reads it, and the setter ACS, the specials and the map share.

#ifndef ZX_SECTORGLOW_H
#define ZX_SECTORGLOW_H

#include "features/sector-glow/computation/sectorglow_compute.h"
#include "textures/textures.h"

struct sector_t;

namespace zx { namespace sectorglow {

// [Doruk-Aksoy] A sector's glow on one plane (sector_t::floor or ceiling), its own over its flat's GLDEFS glow; `s` the live sector or its render copy.
template <class S> Glow PlaneGlowOf(const S &s, int pos)
{
	const unsigned color = s.planes[pos].GlowColor;
	float flat[3] = { 0.f, 0.f, 0.f };
	float flatHeight = 0.f;
	bool glows = false;
	if (color == kGlowFromFlat)
	{
		FTexture *tex = TexMan[s.GetTexture(pos)];
		glows = tex != NULL && tex->isGlowing();
		if (glows)
		{
			tex->GetGlowColor(flat);
			flatHeight = (float)tex->gl_info.GlowHeight;
		}
	}
	return ComputePlaneGlow(color, s.planes[pos].GlowHeight, glows, flat, flatHeight);
}

// [Doruk-Aksoy] Gives each sector tagged `tag` this glow on one plane, as ACS SetSectorGlow and the specials do; a server sends it with the sector's other state.
void SetSectorGlow(int tag, int pos, unsigned color, float height);

}} // namespace zx::sectorglow

#endif
