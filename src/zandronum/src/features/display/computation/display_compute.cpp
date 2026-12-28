// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/display/computation/display_compute.h"

namespace zx { namespace display {

namespace {

// [Doruk-Aksoy] NaN, which a console can put in a cvar, reads as `lo`, so the shader never gets one.
float Clamp(float v, float lo, float hi) { return v > lo ? (v > hi ? hi : v) : lo; }

} // namespace

GammaCurve ComputeGammaCurve(float gamma, float contrast, float brightness)
{
	GammaCurve curve;
	curve.invGamma = 1.f / Clamp(gamma, 0.1f, 4.f);
	curve.contrast = Clamp(contrast, 0.1f, 3.f);
	// [Doruk-Aksoy] Contrast turns about level 127 of 255 and full brightness adds 128, as the ramp's entries had it.
	curve.offset = (1.f - curve.contrast) * 127.f / 255.f;
	curve.brightness = Clamp(brightness, -0.8f, 0.8f) * 128.f / 255.f;
	return curve;
}

int ComputePaletteBrightness(const unsigned *argb, int count)
{
	int rr = 0, gg = 0, bb = 0;
	for (int i = 0; i < count; i++)
	{
		rr += (argb[i] >> 16) & 255;
		gg += (argb[i] >> 8) & 255;
		bb += argb[i] & 255;
	}
	// [rc4l] UpdatePalette divides by 256 whatever the count, as the palette always has 256 entries.
	rr >>= 8; gg >>= 8; bb >>= 8;
	return (rr * 77 + gg * 143 + bb * 35) / 255;
}

}} // namespace zx::display
