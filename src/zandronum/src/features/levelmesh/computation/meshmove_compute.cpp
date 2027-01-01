// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/levelmesh/computation/meshmove_compute.h"

#include <cmath>

#include "features/levelmesh/computation/wallbatch_compute.h"

namespace zx { namespace levelmesh {

namespace {

// [Doruk-Aksoy] How far off a point a vertex may be, as the bake works its far end out from the near one, and how much a wall that moved whole may differ in length.
const float kAtPoint = 1.f / 32;
const float kSameLength = 1.f / 128;
const float kSameWay = 1.f / 2048;

float LengthOf(const WallPoints &p)
{
	return std::hypot(p.x[1] - p.x[0], p.y[1] - p.y[0]);
}

int PointOf(const MeshVertex &v, const WallPoints &p)
{
	int at = 0;
	while (at < p.count && (std::fabs(v.x - p.x[at]) > kAtPoint || std::fabs(v.y - p.y[at]) > kAtPoint)) at++;
	return at;
}

} // namespace

void WallPoints::Add(float px, float py, float part)
{
	// [Doruk-Aksoy] Past what it holds it never moves, since it has no points then, however many more come.
	if (count == kMaxWallPoints || (count == 0 && part > 0.f))
	{
		count = 0;
		return;
	}
	x[count] = px;
	y[count] = py;
	along[count++] = part;
}

WallMove ComputeWallMove(const WallPoints &was, const WallPoints &now)
{
	if (was.count < 2 || was.count != now.count) return kWallChanges;
	const float had = LengthOf(was);
	bool stays = true;
	for (int i = 0; i < was.count; i++)
	{
		if (std::fabs(was.along[i] - now.along[i]) * had > kSameLength) return kWallChanges;
		stays = stays && was.x[i] == now.x[i] && was.y[i] == now.y[i];
	}
	if (stays) return kWallStays;
	return had > 4 * kAtPoint && std::fabs(had - LengthOf(now)) <= kSameLength ? kWallMoves : kWallChanges;
}

bool ComputeMoveVertices(MeshVertex *verts, unsigned count, const WallPoints &was, const WallPoints &now)
{
	for (unsigned i = 0; i < count; i++)
		if (PointOf(verts[i], was) == was.count) return false;
	for (unsigned i = 0; i < count; i++)
	{
		const int at = PointOf(verts[i], was);
		verts[i].x = now.x[at];
		verts[i].y = now.y[at];
	}
	return true;
}

bool ComputeWallFacing(const WallPoints &points, float &x, float &z)
{
	const float dx = points.x[1] - points.x[0], dy = points.y[1] - points.y[0], length = std::sqrt(dx * dx + dy * dy);
	if (length <= 0.0001f) return false;
	x = dy / length;
	z = -dx / length;
	return true;
}

bool ComputeSameFacing(float ax, float az, float bx, float bz)
{
	return std::fabs(ax - bx) <= kSameWay && std::fabs(az - bz) <= kSameWay;
}

void ComputeFanTriangles(const MeshVertex *corners, int n, bool reversed, MeshVertex *out)
{
	for (int t = 0; t < n - 2; t++)
		for (int c = 0; c < 3; c++) *out++ = corners[ComputeFanTriangleVertex(n, t, reversed ? 2 - c : c)];
}

}} // namespace zx::levelmesh
