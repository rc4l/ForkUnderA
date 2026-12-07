// [MGOOOOOO] See vizgate_compute.h.
// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO
#include "features/hitboxviz/computation/vizgate_compute.h"

namespace zx { namespace hitboxviz {

float ResolveLineWidth(float requested, float glMin, float glMax)
{
	if (glMax < glMin)
		return glMin;
	if (requested < glMin)
		return glMin;
	if (requested > glMax)
		return glMax;
	return requested;
}

BoxSectors ComputeBoxSectors(bool xray, const int *walked, int walkedCount, int sectorCount)
{
	BoxSectors from;
	from.walked = xray ? 0 : walked;
	from.count = xray ? sectorCount : walkedCount;
	return from;
}

}} // namespace zx::hitboxviz
