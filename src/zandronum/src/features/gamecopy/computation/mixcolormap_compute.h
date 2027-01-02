// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Whether a 3D floor's colormap is its model's own or one mixed with its sector's fog.

#ifndef ZX_MIXCOLORMAP_COMPUTE_H
#define ZX_MIXCOLORMAP_COMPUTE_H

namespace zx { namespace gamecopy {

// [Doruk-Aksoy] True when either sector has fog, unless the 3D floor's flags (FF_FADEWALLS, FF_FOG) keep its model's colormap.
inline bool ComputeMixesColormaps(unsigned targetFade, unsigned modelFade, bool keepsModels)
{
	return !keepsModels && (targetFade != 0 || modelFade != 0);
}

}} // namespace zx::gamecopy

#endif // ZX_MIXCOLORMAP_COMPUTE_H
