// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/slider-mouse-step/computation/slidermousestep_compute.h"

#include <cmath>

namespace zx { namespace slidermousestep {

double ComputeSliderMouseValue(double dragged, double min, double max, double step)
{
	if (!(step > 0)) return dragged;
	const double stop = std::floor(dragged / step + 0.5) * step;
	const double end = dragged - min < max - dragged ? min : max;
	// [rc4l] The ends are always stops, and a multiple past either is never nearer than that end.
	return std::fabs(dragged - end) <= std::fabs(dragged - stop) ? end : stop;
}

int ComputeSliderMouseValueInt(int dragged, int min, int max, double step)
{
	return (int)std::floor(ComputeSliderMouseValue(dragged, min, max, step) + 0.5);
}

}} // namespace zx::slidermousestep
