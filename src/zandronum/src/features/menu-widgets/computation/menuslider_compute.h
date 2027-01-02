// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

// [rc4l] An option menu's slider: where its bar, knob and number go, and the number as it is shown and typed.
#ifndef ZX_MENUSLIDER_COMPUTE_H
#define ZX_MENUSLIDER_COMPUTE_H

#include <string>

namespace zx
{

// [rc4l] In menu pixels; the short bar is for a screen too narrow for the long one and its number.
const int kSliderBar = 92;
const int kSliderShortBar = 52;
const int kSliderKnob = 6;
const int kColorKnob = 7;

struct SliderPlace
{
	int length;			// [rc4l] The bar's, in menu pixels.
	int number;			// [rc4l] Where the number starts, in screen pixels.
	bool numberFits;

	SliderPlace() : length(kSliderBar), number(0), numberFits(false) {}
};

// [rc4l] A bar starting at pixel `x` of a screen `width` across, at `scale` pixels to a menu pixel, its widest number `numberWidth` menu pixels.
SliderPlace ComputeSliderPlace(int x, int width, int scale, int numberWidth);

// [rc4l] How much of the range from `min` to `max` lies below `value`, 0 to 1.
double ComputeSliderFraction(double value, double min, double max);

// [rc4l] How far into the bar the knob starts, in menu pixels.
int ComputeSliderKnob(double fraction, int length, int knob = kSliderKnob);

// [rc4l] The fraction that puts the knob's middle `pixels` into the bar.
double ComputeSliderFractionAt(int pixels, int length, int scale, int knob = kSliderKnob);

// [rc4l] The colour a colour slider's bar shows `column` menu pixels in: `color` with the part at bit `shift` as the knob would set it there.
unsigned ComputeColorTrack(unsigned color, int shift, int column, int length);

// [rc4l] The same colour on the bar's darker lowest line.
unsigned ComputeColorShade(unsigned color);

// [rc4l] The number beside a slider, with more than its `digits` when a few more say exactly what it is, such as a typed 0.525.
std::string ComputeSliderText(double value, int digits);

// [rc4l] The number as it opens for typing, with as many digits as read back as the same value.
std::string ComputeSliderEditText(double value, int digits);

// [rc4l] Whether what was typed is a plain number, and which.
bool ComputeSliderTyped(const std::string &text, double &value);

} // namespace zx

#endif // ZX_MENUSLIDER_COMPUTE_H
