// [MGOOOOOO] See boxedges_compute.h.
// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO
#include "features/hitboxviz/computation/boxedges_compute.h"

namespace zx { namespace hitboxviz {

namespace
{
	inline void Emit(Vertex3 *&out, float x, float y, float z)
	{
		out->x = x;
		out->y = y;
		out->z = z;
		++out;
	}
}

unsigned int BuildBoxEdges(float centerX, float centerY, float bottomZ, float radius, float height, Vertex3 *out)
{
	return BuildPrismEdges(centerX, centerY, bottomZ, radius, height, zx::hitshape::kHitSidesBox, out);
}

unsigned int BuildPrismEdges(float centerX, float centerY, float bottomZ, float radius, float height, int sides, Vertex3 *out)
{
	if (radius <= 0.f || height <= 0.f)
		return 0;

	sides = zx::hitshape::ComputeHitSides(sides);
	const float topZ = bottomZ + height;
	Vertex3 *const start = out;

	// [MGOOOOOO] Walked from the corner past the face looking down -x, which for the box is (-r, -r) as its corners always began.
	for (int i = 0; i < sides; ++i)
	{
		const zx::hitshape::HitCorner c0 = zx::hitshape::ComputeHitCorner(sides, sides / 2 + i);
		const zx::hitshape::HitCorner c1 = zx::hitshape::ComputeHitCorner(sides, sides / 2 + i + 1);

		const float x0 = centerX + radius * static_cast<float>(c0.x);
		const float y0 = centerY + radius * static_cast<float>(c0.y);
		const float x1 = centerX + radius * static_cast<float>(c1.x);
		const float y1 = centerY + radius * static_cast<float>(c1.y);

		// bottom face
		Emit(out, x0, y0, bottomZ);
		Emit(out, x1, y1, bottomZ);
		// top face
		Emit(out, x0, y0, topZ);
		Emit(out, x1, y1, topZ);
		// corner post joining the two
		Emit(out, x0, y0, bottomZ);
		Emit(out, x0, y0, topZ);
	}

	return static_cast<unsigned int>(out - start);
}

bool ComputeAttackPrismShown(float radius, float height, float attackRadius, float attackHeight, int attackSides)
{
	return attackRadius != radius || attackHeight != height || zx::hitshape::ComputeHitSides(attackSides) != zx::hitshape::kHitSidesBox;
}

unsigned int BuildPlaneMarker(float centerX, float centerY, float planeZ, float radius, Vertex3 *out)
{
	if (radius <= 0.f)
		return 0;

	Vertex3 *const start = out;

	Emit(out, centerX - radius, centerY - radius, planeZ);
	Emit(out, centerX + radius, centerY + radius, planeZ);
	Emit(out, centerX - radius, centerY + radius, planeZ);
	Emit(out, centerX + radius, centerY - radius, planeZ);

	return static_cast<unsigned int>(out - start);
}

BlastPrism ComputeBlastPrism(float x, float y, float z, float distance)
{
	BlastPrism prism;
	prism.centerX = x;
	prism.centerY = y;
	prism.bottomZ = z - distance;
	prism.radius  = distance;
	prism.height  = distance * 2.f;
	return prism;
}

int ClampFullDamageDistance(int distance, int fulldamagedistance)
{
	// Matches p_map.cpp: clamp<int>(fulldamagedistance, 0, bombdistance - 1). A non-positive
	// distance means there is no blast at all, so there is no inner region either.
	if (distance <= 0)
		return 0;
	if (fulldamagedistance < 0)
		return 0;
	if (fulldamagedistance > distance - 1)
		return distance - 1;
	return fulldamagedistance;
}

}} // namespace zx::hitboxviz
