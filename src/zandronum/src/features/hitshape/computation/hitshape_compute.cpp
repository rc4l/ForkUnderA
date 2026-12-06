// [MGOOOOOO] See hitshape_compute.h.
// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO
#include "features/hitshape/computation/hitshape_compute.h"

#include <limits>

namespace zx { namespace hitshape {

namespace
{
	// [MGOOOOOO] Each side count's 16.16 face normals from 0 to 45 degrees, which the polygon's mirror symmetry turns into all its others.
	const HitNormal kOctant[kHitSidesMax / 4][5] = {
		{ { 65536, 0 } },
		{ { 65536, 0 }, { 46341, 46341 } },
		{ { 65536, 0 }, { 56756, 32768 } },
		{ { 65536, 0 }, { 60547, 25080 }, { 46341, 46341 } },
		{ { 65536, 0 }, { 62328, 20252 }, { 53020, 38521 } },
		{ { 65536, 0 }, { 63303, 16962 }, { 56756, 32768 }, { 46341, 46341 } },
		{ { 65536, 0 }, { 63893, 14583 }, { 59046, 28435 }, { 51238, 40861 } },
		{ { 65536, 0 }, { 64277, 12785 }, { 60547, 25080 }, { 54491, 36410 }, { 46341, 46341 } },
	};

	// [MGOOOOOO] An offset past 2^44 raw units (2^28 map units) is far outside any hit shape, and capping it keeps the products below 2^62.
	const int64_t kGaugeLimit = INT64_C(1) << 44;

	inline int64_t CappedMagnitude(int64_t v)
	{
		if (v < 0)
			return v < -kGaugeLimit ? kGaugeLimit : -v;
		return v > kGaugeLimit ? kGaugeLimit : v;
	}

	inline const HitNormal *OctantOf(int sides)
	{
		return kOctant[sides / 4 - 1];
	}

	inline double Unit(int32_t v)
	{
		return v / 65536.0;
	}
}

int ComputeHitSides(int requested)
{
	if (requested < 8)
		return kHitSidesBox;
	if (requested > kHitSidesMax)
		return kHitSidesMax;
	return requested - requested % 4;
}

HitNormal ComputeHitNormal(int sides, int face)
{
	sides = ComputeHitSides(sides);
	const int quarter = sides / 4;
	face = ((face % sides) + sides) % sides;
	const int j = face % quarter;
	const HitNormal *octant = OctantOf(sides);
	// [MGOOOOOO] A face past 45 degrees mirrors the one as far short of 90.
	const HitNormal n = j <= sides / 8 ? octant[j] : HitNormal{ octant[quarter - j].y, octant[quarter - j].x };
	switch (face / quarter)
	{
	case 1:
		return HitNormal{ -n.y, n.x };
	case 2:
		return HitNormal{ -n.x, -n.y };
	case 3:
		return HitNormal{ n.y, -n.x };
	default:
		return n;
	}
}

HitCorner ComputeHitCorner(int sides, int face)
{
	const HitNormal a = ComputeHitNormal(sides, face);
	const HitNormal b = ComputeHitNormal(sides, face + 1);
	const double ax = Unit(a.x), ay = Unit(a.y), bx = Unit(b.x), by = Unit(b.y);
	// [MGOOOOOO] The point both faces' lines pass through, so the drawn corner is where the hit test's faces meet.
	const double det = ax * by - ay * bx;
	return HitCorner{ (by - ay) / det, (ax - bx) / det };
}

int64_t ComputeHitGauge(int64_t dx, int64_t dy, int sides)
{
	sides = ComputeHitSides(sides);
	// [MGOOOOOO] Folded into the first 45 degrees, where the polygon's mirror symmetry puts the nearest face.
	int64_t a = CappedMagnitude(dx);
	int64_t b = CappedMagnitude(dy);
	if (b > a)
	{
		const int64_t t = a;
		a = b;
		b = t;
	}
	const HitNormal *octant = OctantOf(sides);
	int64_t gauge = a;
	for (int j = 1; j <= sides / 8; ++j)
	{
		const int64_t along = (octant[j].x * a + octant[j].y * b) >> 16;
		if (along > gauge)
			gauge = along;
	}
	return gauge;
}

HitSpan ComputeHitRaySpan(double ox, double oy, double dx, double dy, double radius, int sides)
{
	const HitSpan miss = { false, 0.0, 0.0 };
	// [MGOOOOOO] Written as "not greater" so a NaN radius misses too.
	if (!(radius > 0.0))
		return miss;
	sides = ComputeHitSides(sides);
	double enter = -std::numeric_limits<double>::infinity();
	double exit = std::numeric_limits<double>::infinity();
	for (int face = 0; face < sides; ++face)
	{
		const HitNormal n = ComputeHitNormal(sides, face);
		const double room = radius - (Unit(n.x) * ox + Unit(n.y) * oy);
		const double toward = Unit(n.x) * dx + Unit(n.y) * dy;
		if (toward == 0.0)
		{
			// [MGOOOOOO] A line running along a face is inside it only on its inner side.
			if (room < 0.0)
				return miss;
			continue;
		}
		const double t = room / toward;
		if (toward < 0.0)
			enter = t > enter ? t : enter;
		else
			exit = t < exit ? t : exit;
	}
	if (enter > exit)
		return miss;
	return HitSpan{ true, enter, exit };
}

HitMeet ComputeHitTraceMeet(double ox, double oy, double dx, double dy, double radius, int sides, bool crossSection)
{
	const HitMeet miss = { false, 0.0 };
	const HitSpan span = ComputeHitRaySpan(ox, oy, dx, dy, radius, sides);
	if (!span.hit)
		return miss;
	if (crossSection)
	{
		// [MGOOOOOO] Counted where the line passes level with the centre, and only ahead of the start.
		const double length = dx * dx + dy * dy;
		const double frac = length > 0.0 ? -(ox * dx + oy * dy) / length : 0.0;
		return frac >= 0.0 ? HitMeet{ true, frac } : miss;
	}
	if (span.exit < 0.0)
		return miss;
	return HitMeet{ true, span.enter > 0.0 ? span.enter : 0.0 };
}

}} // namespace zx::hitshape
