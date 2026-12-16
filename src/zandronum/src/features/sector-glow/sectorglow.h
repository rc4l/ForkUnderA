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

// [Doruk-Aksoy] A flat's GLDEFS glow, read from the texture; on a thread that may touch textures.
inline FlatGlow FlatGlowOf(FTexture *tex)
{
	FlatGlow f = { false, { 0.f, 0.f, 0.f }, 0.f };
	f.glows = tex != NULL && tex->isGlowing();
	if (f.glows)
	{
		tex->GetGlowColor(f.color);
		f.height = (float)tex->gl_info.GlowHeight;
	}
	return f;
}

// [Doruk-Aksoy] Room to publish the glows of `textures` flats; on the main thread while no lane reads them.
void ReservePublishedGlows(int textures);
// [Doruk-Aksoy] Publishes flat `texture`'s glow for PublishedFlatGlow unless it already is; on the main thread only.
void PublishFlatGlow(int texture, const FlatGlow &f);
// [Doruk-Aksoy] The glow published for flat `texture`, from any thread, which never reads the texture: false when none is.
bool PublishedFlatGlow(int texture, FlatGlow &f);
// [Doruk-Aksoy] Lets go of every published glow, as the textures are deleted; while no lane reads them.
void ForgetPublishedGlows();

// [Doruk-Aksoy] A plane's glow, its own over the flat's glow that `flatOf(id, f)` gives: false when that gives none.
template <class S, class F> bool PlaneGlowWith(const S &s, int pos, F flatOf, Glow &out)
{
	const unsigned color = s.planes[pos].GlowColor;
	FlatGlow f = { false, { 0.f, 0.f, 0.f }, 0.f };
	if (color == kGlowFromFlat && !flatOf(s.GetTexture(pos), f)) return false;
	out = ComputePlaneGlow(color, s.planes[pos].GlowHeight, f.glows, f.color, f.height);
	return true;
}

// [Doruk-Aksoy] A sector's glow on one plane (sector_t::floor or ceiling), its own over its flat's GLDEFS glow; `s` the live sector or its render copy.
template <class S> Glow PlaneGlowOf(const S &s, int pos)
{
	Glow g;
	PlaneGlowWith(s, pos, [](FTextureID id, FlatGlow &f) { f = FlatGlowOf(TexMan[id]); return true; }, g);
	return g;
}

// [Doruk-Aksoy] PlaneGlowOf, publishing the flat's glow for the lanes; on the main thread only.
template <class S> Glow PublishPlaneGlow(const S &s, int pos)
{
	Glow g;
	PlaneGlowWith(s, pos, [](FTextureID id, FlatGlow &f) { f = FlatGlowOf(TexMan[id]); PublishFlatGlow(id.GetIndex(), f); return true; }, g);
	return g;
}

// [Doruk-Aksoy] PlaneGlowOf from what the main thread published, on a lane beside it: false when its flat's glow is not yet.
template <class S> bool PublishedPlaneGlow(const S &s, int pos, Glow &out)
{
	return PlaneGlowWith(s, pos, [](FTextureID id, FlatGlow &f) { return PublishedFlatGlow(id.GetIndex(), f); }, out);
}

// [Doruk-Aksoy] Gives each sector tagged `tag` this glow on one plane, as ACS SetSectorGlow and the specials do; a server sends it with the sector's other state.
void SetSectorGlow(int tag, int pos, unsigned color, float height);

}} // namespace zx::sectorglow

#endif
