// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] What a frame buffer applies to the screen as a whole, for any renderer: the gamma curve and the palette's brightness.

#ifndef ZX_DISPLAY_COMPUTE_H
#define ZX_DISPLAY_COMPUTE_H

namespace zx { namespace display {

// [Doruk-Aksoy] What the present shader applies to each channel v in 0..1: pow(max(v * contrast + offset, 0), invGamma) + brightness.
struct GammaCurve
{
	float invGamma;
	float contrast;
	float offset;
	float brightness;
};

// [Doruk-Aksoy] Doomsday's gamma, contrast and brightness curve, as the monitor's gamma ramp used to hold it, each input clamped first.
GammaCurve ComputeGammaCurve(float gamma, float contrast, float brightness);

// [rc4l] The palette's average brightness, which darkens a colormap's screen tint as UpdatePalette works it out; `argb` holds `count` PalEntry values.
int ComputePaletteBrightness(const unsigned *argb, int count);

}} // namespace zx::display

#endif // ZX_DISPLAY_COMPUTE_H
