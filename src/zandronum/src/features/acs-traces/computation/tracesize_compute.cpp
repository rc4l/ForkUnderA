// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/acs-traces/computation/tracesize_compute.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include "features/hitshape/computation/hitshape_compute.h"

namespace zx { namespace acstraces {

namespace {

const double kInf = std::numeric_limits<double>::infinity();
const PadSpan kMiss = { false, 0.0, 0.0 };
const int32_t kMaxTraceSize = 256 << 16;

PadSpan Both(const PadSpan &a, const PadSpan &b)
{
	const double enter = std::max(a.enter, b.enter), exit = std::min(a.exit, b.exit);
	return a.hit && b.hit && enter <= exit ? PadSpan{ true, enter, exit } : kMiss;
}

PadSpan Either(const PadSpan &a, const PadSpan &b)
{
	if (!a.hit)
		return b;
	if (!b.hit)
		return a;
	return PadSpan{ true, std::min(a.enter, b.enter), std::max(a.exit, b.exit) };
}

// [Doruk-Aksoy] The line's span inside the disc of `r` round (cx, cy).
PadSpan DiscSpan(double ox, double oy, double dx, double dy, double cx, double cy, double r)
{
	const double fx = ox - cx, fy = oy - cy;
	const double a = dx * dx + dy * dy, b = 2.0 * (fx * dx + fy * dy), c = fx * fx + fy * fy - r * r;
	if (a == 0.0)
		return c <= 0.0 ? PadSpan{ true, -kInf, kInf } : kMiss;
	const double disc = b * b - 4.0 * a * c;
	if (disc < 0.0)
		return kMiss;
	const double s = std::sqrt(disc);
	return PadSpan{ true, (-b - s) / (2.0 * a), (-b + s) / (2.0 * a) };
}

struct Vec
{
	double x, y;
};

Vec CornerOf(int sides, int k, double radius)
{
	const hitshape::HitCorner c = hitshape::ComputeHitCorner(sides, k);
	return Vec{ c.x * radius, c.y * radius };
}

Vec NormalOf(int sides, int face)
{
	const hitshape::HitNormal n = hitshape::ComputeHitNormal(sides, face);
	return Vec{ n.x / 65536.0, n.y / 65536.0 };
}

double PointSegmentDistance(double px, double py, const Vec &a, const Vec &b)
{
	const double vx = b.x - a.x, vy = b.y - a.y, len = vx * vx + vy * vy;
	const double t = len > 0.0 ? std::min(1.0, std::max(0.0, ((px - a.x) * vx + (py - a.y) * vy) / len)) : 0.0;
	return std::hypot(a.x + t * vx - px, a.y + t * vy - py);
}

PadSpan FromHit(const hitshape::HitSpan &s)
{
	return s.hit ? PadSpan{ true, s.enter, s.exit } : kMiss;
}

int BlockOf(double at, int count)
{
	const double b = std::floor(at);
	return b < 0.0 ? 0 : b > double(count - 1) ? count - 1 : int(b);
}

} // namespace

PadSpan ComputeSlabSpan(double z0, double dz, double lo, double hi)
{
	if (dz == 0.0)
		return z0 >= lo && z0 <= hi ? PadSpan{ true, -kInf, kInf } : kMiss;
	const double a = (lo - z0) / dz, b = (hi - z0) / dz;
	return a <= b ? PadSpan{ true, a, b } : PadSpan{ true, b, a };
}

PadSpan ComputePaddedSpan(double ox, double oy, double dx, double dy, double radius, int sides, double pad)
{
	PadSpan span = FromHit(hitshape::ComputeHitRaySpan(ox, oy, dx, dy, radius, sides));
	if (!(pad > 0.0))
		return span;
	sides = hitshape::ComputeHitSides(sides);
	const double r = radius > 0.0 ? radius : 0.0;
	for (int k = 0; k < sides; ++k)
	{
		// [Doruk-Aksoy] Face k runs from corner k-1 to corner k; the band beside it and the disc at its end corner are its part of the grown shape.
		const Vec n = NormalOf(sides, k), a = CornerOf(sides, k - 1 + sides, r), b = CornerOf(sides, k, r);
		const double ta = -n.y * a.x + n.x * a.y, tb = -n.y * b.x + n.x * b.y;
		const PadSpan out = ComputeSlabSpan(n.x * ox + n.y * oy, n.x * dx + n.y * dy, r, r + pad);
		const PadSpan along = ComputeSlabSpan(-n.y * ox + n.x * oy, -n.y * dx + n.x * dy, std::min(ta, tb), std::max(ta, tb));
		span = Either(span, Both(out, along));
		span = Either(span, DiscSpan(ox, oy, dx, dy, b.x, b.y, pad));
	}
	return span;
}

double ComputeSegmentShapeGap(double ox, double oy, double dx, double dy, double radius, int sides)
{
	const PadSpan through = Both(FromHit(hitshape::ComputeHitRaySpan(ox, oy, dx, dy, radius, sides)), PadSpan{ true, 0.0, 1.0 });
	if (through.hit)
		return 0.0;
	sides = hitshape::ComputeHitSides(sides);
	const double r = radius > 0.0 ? radius : 0.0;
	const Vec start = { ox, oy }, end = { ox + dx, oy + dy };
	double best = kInf;
	for (int k = 0; k < sides; ++k)
	{
		const Vec a = CornerOf(sides, k - 1 + sides, r), b = CornerOf(sides, k, r);
		best = std::min(best, PointSegmentDistance(b.x, b.y, start, end));
		best = std::min(best, PointSegmentDistance(start.x, start.y, a, b));
		best = std::min(best, PointSegmentDistance(end.x, end.y, a, b));
	}
	return best;
}

double ComputeSegmentSlabGap(double z0, double dz, double lo, double hi)
{
	const double low = std::min(z0, z0 + dz), high = std::max(z0, z0 + dz);
	return high < lo ? lo - high : low > hi ? low - hi : 0.0;
}

PadMeet ComputePaddedMeet(const PadTrace &trace, const PadBox &box)
{
	const PadMeet miss = { false, 0.0, false, 0.0, 0.0 };
	const PadSpan unit = { true, 0.0, 1.0 };
	const PadSpan touch = Both(Both(ComputePaddedSpan(trace.ox, trace.oy, trace.dx, trace.dy, box.radius, box.sides, trace.pad),
		ComputeSlabSpan(trace.oz, trace.dz, box.bottom - trace.padZ, box.top + trace.padZ)), unit);
	if (!touch.hit)
		return miss;
	const PadSpan line = Both(Both(FromHit(hitshape::ComputeHitRaySpan(trace.ox, trace.oy, trace.dx, trace.dy, box.radius, box.sides)),
		ComputeSlabSpan(trace.oz, trace.dz, box.bottom, box.top)), unit);
	if (line.hit)
		return PadMeet{ true, touch.enter, true, 0.0, 0.0 };
	// [Doruk-Aksoy] The gaps are measured over the stretch where the beam touches the box.
	const double t = touch.enter, len = touch.exit - touch.enter;
	return PadMeet{ true, t, false,
		ComputeSegmentShapeGap(trace.ox + trace.dx * t, trace.oy + trace.dy * t, trace.dx * len, trace.dy * len, box.radius, box.sides),
		ComputeSegmentSlabGap(trace.oz + trace.dz * t, trace.dz * len, box.bottom, box.top) };
}

std::vector<BlockRun> ComputePaddedBlockRuns(double x1, double y1, double dx, double dy, double pad, double orgx, double orgy, double block, int width, int height)
{
	std::vector<BlockRun> runs;
	if (width <= 0 || height <= 0)
		return runs;
	const double lowX = std::min(x1, x1 + dx) - pad, highX = std::max(x1, x1 + dx) + pad;
	if (highX < orgx || lowX >= orgx + block * width)
		return runs;
	const int bx0 = BlockOf((lowX - orgx) / block, width), bx1 = BlockOf((highX - orgx) / block, width);
	for (int bx = bx0; bx <= bx1; ++bx)
	{
		// [Doruk-Aksoy] The stretch of the segment within `pad` of this column across x, and the rows within `pad` of it across y.
		double t0 = 0.0, t1 = 1.0;
		if (dx != 0.0)
		{
			const double lo = orgx + bx * block - pad, hi = lo + block + 2.0 * pad;
			const double ta = (lo - x1) / dx, tb = (hi - x1) / dx;
			t0 = std::max(0.0, std::min(ta, tb));
			t1 = std::min(1.0, std::max(ta, tb));
		}
		const double ya = y1 + dy * t0, yb = y1 + dy * t1;
		const double lowY = std::min(ya, yb) - pad, highY = std::max(ya, yb) + pad;
		if (highY < orgy || lowY >= orgy + block * height)
			continue;
		runs.push_back(BlockRun{ bx, BlockOf((lowY - orgy) / block, height), BlockOf((highY - orgy) / block, height) });
	}
	return runs;
}

bool ComputeTraceSizeValid(int32_t radius, int32_t height)
{
	return radius >= 0 && height >= 0 && radius <= kMaxTraceSize && height <= kMaxTraceSize;
}

}} // namespace zx::acstraces
