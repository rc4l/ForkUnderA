// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/menu-widgets/computation/menuslider_compute.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>

namespace zx
{

namespace
{

// [rc4l] Where the number starts past the long bar, as the classic slider of twelve cells has it.
const int kNumberGap = 100;
const int kShorter = kSliderBar - kSliderShortBar;

const int kMostShown = 4;
const int kMostTyped = 9;

std::string Decimals(double value, int digits)
{
	char text[64];
	std::snprintf(text, sizeof(text), "%.*f", digits, value);
	return text;
}

double Read(const std::string &text)
{
	double value = 0;
	ComputeSliderTyped(text, value);
	return value;
}

} // namespace

SliderPlace ComputeSliderPlace(int x, int width, int scale, int numberWidth)
{
	SliderPlace out;
	out.number = x + kNumberGap * scale;
	if (out.number + numberWidth * scale > width)
	{
		out.length = kSliderShortBar;
		out.number -= kShorter * scale;
	}
	out.numberFits = (out.number + numberWidth * scale <= width);
	return out;
}

double ComputeSliderFraction(double value, double min, double max)
{
	return (max > min) ? std::max(0.0, std::min(1.0, (value - min) / (max - min))) : 0.0;
}

int ComputeSliderKnob(double fraction, int length, int knob)
{
	return static_cast<int>(std::floor(fraction * (length - knob) + 0.5));
}

double ComputeSliderFractionAt(int pixels, int length, int scale, int knob)
{
	const double at = static_cast<double>(pixels) / scale - knob / 2.0;
	return std::max(0.0, std::min(1.0, at / (length - knob)));
}

unsigned ComputeColorTrack(unsigned color, int shift, int column, int length)
{
	// [rc4l] The column's middle, in half pixels.
	const double at = ComputeSliderFractionAt(2 * column + 1, length, 2, kColorKnob);
	return (color & ~(255u << shift)) | (static_cast<unsigned>(at * 255 + 0.5) << shift);
}

unsigned ComputeColorShade(unsigned color)
{
	unsigned out = 0;
	for (int shift = 0; shift < 24; shift += 8)
		out |= (((color >> shift) & 255) * 3 / 4) << shift;
	return out;
}

std::string ComputeSliderText(double value, int digits)
{
	const double close = std::max(1e-5, std::fabs(value) * 1e-6);
	for (int i = digits; i <= std::max(digits, kMostShown); ++i)
	{
		const std::string text = Decimals(value, i);
		if (std::fabs(Read(text) - value) < close)
			return text;
	}
	return Decimals(value, digits);
}

std::string ComputeSliderEditText(double value, int digits)
{
	std::string text = Decimals(value, digits);
	for (int i = digits + 1; i <= kMostTyped && static_cast<float>(Read(text)) != static_cast<float>(value); ++i)
		text = Decimals(value, i);
	return text;
}

bool ComputeSliderTyped(const std::string &text, double &value)
{
	const std::size_t from = text.find_first_not_of(' ');
	if (from == std::string::npos)
		return false;
	const std::size_t end = text.find_last_not_of(' ') + 1;

	std::size_t i = from;
	const bool minus = (text[i] == '-');
	if (minus || text[i] == '+')
		++i;

	double number = 0, part = 1;
	bool digit = false, point = false;
	for (; i < end; ++i)
	{
		const char ch = text[i];
		if (ch == '.' && !point)
			point = true;
		else if (ch >= '0' && ch <= '9')
		{
			digit = true;
			number = number * 10 + (ch - '0');
			if (point)
				part *= 10;
		}
		else
			return false;
	}
	if (!digit)
		return false;

	value = (minus ? -number : number) / part;
	return true;
}

} // namespace zx
