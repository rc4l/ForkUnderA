// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/gamecopy/computation/polysplit_compute.h"

#include <algorithm>
#include <cfloat>
#include <cmath>

namespace zx { namespace gamecopy {

int ComputePolySegSide(bool v1On, bool v2On, int side1, int side2, int centerSide)
{
	// [Doruk-Aksoy] A seg on the partition goes with the polyobject's center, since doors are built flush with their tracks.
	if (v1On) return v2On ? centerSide : side2;
	if (v2On) return side1;
	return side1 != side2 ? kPolySegSplit : side1;
}

PolyBox::PolyBox() : minX(DBL_MAX), minY(DBL_MAX), maxX(-DBL_MAX), maxY(-DBL_MAX) {}

void PolyBox::Take(double x, double y)
{
	minX = std::min(minX, x);
	minY = std::min(minY, y);
	maxX = std::max(maxX, x);
	maxY = std::max(maxY, y);
}

int ComputeBoxPartitionSide(const PolyBox &box, double nx, double ny, double ndx, double ndy, double nlen, double epsilon)
{
	if (box.maxX < box.minX) return kPolySegSplit;
	// [Doruk-Aksoy] R_PointOnSide drops the product's low 32 bits, so nearer than this its answer may differ from the exact one.
	const double kRounded = 8589934592.0;
	const double middle = ndx * ((box.minY + box.maxY) * 0.5 - ny) - ndy * ((box.minX + box.maxX) * 0.5 - nx);
	const double reach = std::fabs(ndx) * (box.maxY - box.minY) * 0.5 + std::fabs(ndy) * (box.maxX - box.minX) * 0.5;
	const double clear = reach + std::max(epsilon * nlen, kRounded);
	if (middle > clear) return kPolySegBack;
	if (middle < -clear) return kPolySegFront;
	return kPolySegSplit;
}

}} // namespace zx::gamecopy
