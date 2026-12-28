// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/display/computation/display_compute.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <limits>

using namespace zx::display;

namespace {

// [Doruk-Aksoy] What the present shader does with a curve, on a level of 0..255.
float Shown(const GammaCurve &c, int level)
{
	float v = level / 255.f * c.contrast + c.offset;
	if (c.invGamma != 1.f) v = powf(std::max(v, 0.f), c.invGamma);
	return std::min(std::max(v + c.brightness, 0.f), 1.f) * 255.f;
}

// [Doruk-Aksoy] The level the monitor's gamma ramp, which this curve replaced, showed for one: the ramp's formula, its entries in 256ths of a level.
float Ramp(float gamma, float contrast, float brightness, int level)
{
	const double invgamma = 1 / gamma;
	double val = level * contrast - (contrast - 1) * 127;
	if (gamma != 1) val = pow(val, invgamma) / pow(255., invgamma - 1);
	val += brightness * 128;
	return val > 0 ? (float)std::min(val, 255.) : 0.f;
}

} // namespace

TEST(Display, TheDefaultCurveChangesNothing)
{
	const GammaCurve c = ComputeGammaCurve(1.f, 1.f, 0.f);
	EXPECT_EQ(c.invGamma, 1.f);   // [Doruk-Aksoy] exactly, since the shader skips its pow on it
	EXPECT_EQ(c.contrast, 1.f);
	EXPECT_EQ(c.offset, 0.f);
	EXPECT_EQ(c.brightness, 0.f);
}

TEST(Display, TheCurveShowsWhatTheMonitorsRampDid)
{
	const float settings[][3] = { { 1.f, 1.f, 0.f }, { 2.f, 1.f, 0.f }, { 0.75f, 1.f, 0.f }, { 3.f, 1.f, 0.3f }, { 1.f, 2.f, 0.f },
		{ 1.f, 0.5f, 0.f }, { 1.f, 1.f, -0.4f }, { 1.5f, 0.6f, 0.2f }, { 1.4f, 1.3f, -0.1f } };
	for (const auto &s : settings)
	{
		const GammaCurve c = ComputeGammaCurve(s[0], s[1], s[2]);
		for (int level = 0; level < 256; level++)
			EXPECT_NEAR(Shown(c, level), Ramp(s[0], s[1], s[2], level), 0.01f) << s[0] << " " << s[1] << " " << s[2] << " at " << level;
	}
}

// [Doruk-Aksoy] High contrast pushes the low levels below black, whose pow is NaN; they are black, then raised by the brightness as black is.
TEST(Display, LevelsBelowBlackUnderGammaAreBlack)
{
	const GammaCurve c = ComputeGammaCurve(2.f, 3.f, 0.f);
	EXPECT_EQ(Shown(c, 0), 0.f);
	EXPECT_EQ(Shown(c, 50), 0.f);
	EXPECT_EQ(Shown(c, 255), 255.f);
	EXPECT_NEAR(Shown(ComputeGammaCurve(2.f, 3.f, 0.5f), 0), 64.f, 0.01f);
}

TEST(Display, SettingsOutsideTheirRangeAreClamped)
{
	const GammaCurve over = ComputeGammaCurve(9.f, 9.f, 9.f), most = ComputeGammaCurve(4.f, 3.f, 0.8f);
	EXPECT_EQ(over.invGamma, most.invGamma);
	EXPECT_EQ(over.contrast, most.contrast);
	EXPECT_EQ(over.brightness, most.brightness);
	const float nan = std::numeric_limits<float>::quiet_NaN();
	const GammaCurve under = ComputeGammaCurve(-1.f, 0.f, -9.f), none = ComputeGammaCurve(nan, nan, nan);
	EXPECT_FLOAT_EQ(under.invGamma, 10.f);
	EXPECT_EQ(none.invGamma, under.invGamma);
	EXPECT_EQ(none.contrast, under.contrast);
	EXPECT_EQ(none.offset, under.offset);
	EXPECT_EQ(none.brightness, under.brightness);
}

TEST(Display, PaletteBrightnessIsTheWeightedAverage)
{
	unsigned white[256], grey[256];
	for (int i = 0; i < 256; i++) { white[i] = 0xffffffffu; grey[i] = 0xff808080u; }
	EXPECT_EQ(ComputePaletteBrightness(white, 256), 255);
	EXPECT_EQ(ComputePaletteBrightness(grey, 256), 128);
}
