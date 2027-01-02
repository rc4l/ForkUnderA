// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/hwrender/computation/heightsplit_compute.h"

#include <algorithm>
#include <cmath>

namespace zx { namespace hwrender {

namespace {

// [Doruk-Aksoy] How far two draws may reach into each other, in map units, and still count as side by side, as a glass block's top and its walls do.
const float kTouching = 0.05f;
// [Doruk-Aksoy] How much of the view, as the sine of an angle, two draws share before they count as meeting.
const float kMeets = 5e-4f;

int Corners(const BlendSpan &s, float x[4], float y[4])
{
	if (s.lined)
	{
		x[0] = s.line.x1; y[0] = s.line.y1; x[1] = s.line.x2; y[1] = s.line.y2;
		return 2;
	}
	for (int i = 0; i < 4; i++) { x[i] = i & 1 ? s.area.maxX : s.area.minX; y[i] = i & 2 ? s.area.maxY : s.area.minY; }
	return 4;
}

// [Doruk-Aksoy] Whether the plane lies wholly on one side of the draw's line, and which of them the eye is nearer.
int NearerByLine(const BlendSpan &p, const BlendLine &l, const BlendEye &eye)
{
	const float dx = l.x2 - l.x1, dy = l.y2 - l.y1, len = std::sqrt(dx * dx + dy * dy);
	if (len == 0.f) return 0;
	const auto side = [&](float x, float y) { return ((x - l.x1) * dy - (y - l.y1) * dx) / len; };
	float least = 1e30f, most = -1e30f;
	const auto take = [&](float x, float y) { const float s = side(x, y); least = std::min(least, s); most = std::max(most, s); };
	if (p.corners != nullptr) for (unsigned i = 0; i < p.cornerCount; i++) take(p.corners[i * p.stride], p.corners[i * p.stride + 2]);
	else
	{
		float x[4], y[4];
		for (int i = 0, n = Corners(p, x, y); i < n; i++) take(x[i], y[i]);
	}
	const float at = side(eye.x, eye.y);
	if (least >= -kTouching) return at > 0.f ? 1 : -1;
	if (most <= kTouching) return at < 0.f ? 1 : -1;
	return 0;
}

// [Doruk-Aksoy] On one axis, which of plane and draw the eye is nearer when they lie apart on it, else 0.
int NearerOnAxis(float planeLo, float planeHi, float lo, float hi, float eye)
{
	if (planeHi <= lo + kTouching) return eye < lo ? 1 : -1;
	if (planeLo >= hi - kTouching) return eye > hi ? 1 : -1;
	return 0;
}

}

BlendView ComputeBlendView(const BlendSpan &s, const BlendEye &eye)
{
	float x[4], y[4];
	const int n = Corners(s, x, y);
	BlendView v = { 0.f, 0.f, 0.f, 0.f, true };
	if (!s.lined && eye.x >= s.area.minX - 1.f && eye.x <= s.area.maxX + 1.f && eye.y >= s.area.minY - 1.f && eye.y <= s.area.maxY + 1.f) return v;
	float cx = 0.f, cy = 0.f, least = 2.f, most = -2.f;
	for (int i = 0; i < n; i++) { cx += x[i] / n; cy += y[i] / n; }
	cx -= eye.x; cy -= eye.y;
	for (int i = 0; i < n; i++)
	{
		float dx = x[i] - eye.x, dy = y[i] - eye.y;
		const float len = std::sqrt(dx * dx + dy * dy);
		if (len < 1.f || cx * dx + cy * dy <= 0.f) return v;
		dx /= len; dy /= len;
		const float turn = cx * dy - cy * dx;
		if (i == 0 || turn < least) { least = turn; v.ax = dx; v.ay = dy; }
		if (i == 0 || turn > most) { most = turn; v.bx = dx; v.by = dy; }
	}
	// [Doruk-Aksoy] One past a right angle would let two wide ones miss each other below.
	v.all = v.ax * v.bx + v.ay * v.by < 0.f;
	return v;
}

bool ComputeViewsMeet(const BlendView &a, const BlendView &b)
{
	if (a.all || b.all) return true;
	return a.ax * b.by - a.ay * b.bx > kMeets && b.ax * a.by - b.ay * a.bx > kMeets;
}

int ComputeNearerOfPlane(const BlendSpan &plane, const BlendSpan &s, const BlendEye &eye)
{
	int nearer = NearerOnAxis(plane.area.minX, plane.area.maxX, s.area.minX, s.area.maxX, eye.x);
	if (nearer == 0) nearer = NearerOnAxis(plane.area.minY, plane.area.maxY, s.area.minY, s.area.maxY, eye.y);
	if (nearer == 0 && s.lined) nearer = NearerByLine(plane, s.line, eye);
	return nearer;
}

bool ComputePlaneNeedsSplit(const BlendSpan *spans, const BlendView *views, int plane, int i, const BlendEye &eye)
{
	const BlendSpan &p = spans[plane], &s = spans[i];
	const bool flat = s.surface && s.lo == s.hi;
	if (s.apart || i == plane || (flat && s.lo == p.lo) || !ComputeViewsMeet(views[plane], views[i])) return false;
	const bool above = eye.z >= p.lo, near = above ? s.lo >= p.lo : s.hi <= p.lo, beyond = above ? s.hi <= p.lo : s.lo >= p.lo;
	// [Doruk-Aksoy] One floor and one ceiling about the eye never lie behind one another.
	if (flat && (above != (eye.z >= s.lo) || beyond)) return false;
	int nearer = ComputeNearerOfPlane(p, s, eye);
	if (nearer == 0)
	{
		if (!flat) return true;
		nearer = -1;
	}
	else if (nearer > 0 ? near : beyond) return false;   // [Doruk-Aksoy] a line of sight that passes the nearer at its height is past the other's
	if (nearer > 0 ? p.dist < s.dist : p.dist > s.dist) return false;
	// [Doruk-Aksoy] The walls' order puts a plane by its middle, whatever its distance.
	if (!s.wall) return true;
	const float x = 0.5f * (p.area.minX + p.area.maxX) - eye.x, y = 0.5f * (p.area.minY + p.area.maxY) - eye.y;
	return !(views[i].ax * y - views[i].ay * x > 0.f && x * views[i].by - y * views[i].bx > 0.f);
}

bool ComputeHeightSplits(const BlendSpan *spans, const BlendView *views, int n, const std::vector<int> &planes, const BlendEye &eye, size_t &pairs)
{
	for (int p : planes)
	{
		// [Doruk-Aksoy] With the eye over the plane anything may be seen through it.
		if (views[p].all || pairs < (size_t)n) return true;
		pairs -= n;
		for (int i = 0; i < n; i++) if (ComputePlaneNeedsSplit(spans, views, p, i, eye)) return true;
	}
	return false;
}

}} // namespace zx::hwrender
