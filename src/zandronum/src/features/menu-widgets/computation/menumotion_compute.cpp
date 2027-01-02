// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/menu-widgets/computation/menumotion_compute.h"

#include <algorithm>
#include <cmath>

namespace zx
{

namespace
{

// [rc4l] The time the remaining distance takes to shrink to about a third.
const double kGlideMs = 40.0;

} // namespace

bool ComputeMenuInUse(unsigned now, unsigned lastInput)
{
	return (now - lastInput) < kMenuInUseMs;
}

int StepGlide(Glide &glide, int target, unsigned now, int reach, bool pressed)
{
	if (!glide.started)
	{
		glide.started = true;
		glide.shown = target;
	}
	else if (!pressed || target != glide.target)
	{
		const double from = std::max<double>(target - reach, std::min<double>(glide.shown, target + reach));
		glide.shown = target + (from - target) * std::exp(-static_cast<double>(now - glide.last) / kGlideMs);
		if (std::fabs(target - glide.shown) < 0.5)
			glide.shown = target;
	}
	glide.target = target;
	glide.last = now;
	return static_cast<int>(std::floor(glide.shown + 0.5));
}

RowSpan ComputeShiftedRows(int first, int visible, int total, int shift, double rowPixels)
{
	const int over = (shift != 0) ? static_cast<int>(std::ceil(std::abs(shift) / rowPixels)) : 0;
	RowSpan rows;
	rows.first = std::max(0, first - ((shift > 0) ? over : 0));
	rows.end = std::max(rows.first, std::min(total, first + visible + ((shift < 0) ? over : 0)));
	return rows;
}

} // namespace zx
