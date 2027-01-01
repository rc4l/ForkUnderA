// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Whether two takes of one dynamic light's record part, which holds the records the tic's end took to the light as the handoff finds it.

#ifndef ZX_LIGHTRECORD_COMPUTE_H
#define ZX_LIGHTRECORD_COMPUTE_H

#include <cstddef>

namespace zx { namespace gamecopy {

// [Doruk-Aksoy] The first member two light records part at, NULL when they agree; a spot's cone only between two spots, since a take leaves it unwritten otherwise.
template <class R> const char *ComputeLightRecordDiffers(const R &a, const R &b)
{
#define ZX_LIGHT_SAME(m) if (!(a.m == b.m)) return #m;
	ZX_LIGHT_SAME(id) ZX_LIGHT_SAME(slot) ZX_LIGHT_SAME(target) ZX_LIGHT_SAME(targetRecord) ZX_LIGHT_SAME(x) ZX_LIGHT_SAME(y) ZX_LIGHT_SAME(z)
	ZX_LIGHT_SAME(linkGeneration) ZX_LIGHT_SAME(radius) ZX_LIGHT_SAME(red) ZX_LIGHT_SAME(green) ZX_LIGHT_SAME(blue) ZX_LIGHT_SAME(intensity)
	ZX_LIGHT_SAME(active) ZX_LIGHT_SAME(subtractive) ZX_LIGHT_SAME(additive) ZX_LIGHT_SAME(dontLightSelf) ZX_LIGHT_SAME(dontLightActors)
	ZX_LIGHT_SAME(dontLightOthers) ZX_LIGHT_SAME(dontLightMap) ZX_LIGHT_SAME(attenuated) ZX_LIGHT_SAME(spot) ZX_LIGHT_SAME(links) ZX_LIGHT_SAME(farPlaces)
	if (!a.spot) return NULL;
	ZX_LIGHT_SAME(spotDirection[0]) ZX_LIGHT_SAME(spotDirection[1]) ZX_LIGHT_SAME(spotDirection[2]) ZX_LIGHT_SAME(spotCosInner) ZX_LIGHT_SAME(spotCosOuter)
#undef ZX_LIGHT_SAME
	return NULL;
}

}} // namespace zx::gamecopy

#endif // ZX_LIGHTRECORD_COMPUTE_H
