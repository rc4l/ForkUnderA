// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

#include "features/sbarinfo-snap/computation/hudsnap_compute.h"

#include <cmath>

namespace zx { namespace sbar {

double ComputeHudSnappedStart(double start, double cornerOffset, double artPixels, double virtualUnits)
{
	if (!(artPixels > virtualUnits))
		return start;
	return std::ceil(start - cornerOffset - 0.5) + cornerOffset;
}

double ComputeHudSnappedClip(double edge, bool set, double oldStart, double newStart)
{
	return set ? edge + (newStart - oldStart) : edge;
}

}} // namespace zx::sbar
