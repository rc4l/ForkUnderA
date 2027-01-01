// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The walls and flats of a part of the level that moved whole, put where they went with the vertices they have rather than worked out again.

#ifndef ZX_MESHMOVE_COMPUTE_H
#define ZX_MESHMOVE_COMPUTE_H

#include "features/levelmesh/staticmesh.h"

namespace zx { namespace levelmesh {

// [Doruk-Aksoy] Where a sidedef's wall may have vertices: its start and end, seen from its front, then where its segs divide it; no points for one with more than it holds.
const int kMaxWallPoints = 8;
struct WallPoints
{
	int count = 0;
	float x[kMaxWallPoints], y[kMaxWallPoints];
	float along[kMaxWallPoints];   // [Doruk-Aksoy] how much of the wall is before it
	void Add(float px, float py, float part);
};

// [Doruk-Aksoy] What a wall whose points are elsewhere needs: nothing, its vertices put at the new ones, or a bake since it is another length or divided elsewhere.
enum WallMove { kWallStays, kWallMoves, kWallChanges };
WallMove ComputeWallMove(const WallPoints &was, const WallPoints &now);

// [Doruk-Aksoy] Puts each vertex where the point it was at is now; false, with none moved, when one was at none.
bool ComputeMoveVertices(MeshVertex *verts, unsigned count, const WallPoints &was, const WallPoints &now);

// [Doruk-Aksoy] The way a wall faces in the mesh's x and z, false for one with no length.
bool ComputeWallFacing(const WallPoints &points, float &x, float &z);
// [Doruk-Aksoy] Whether two such are near enough that light falls on both alike.
bool ComputeSameFacing(float ax, float az, float bx, float bz);

// [Doruk-Aksoy] The triangles of a convex fan of n corners, the other way round for a surface seen from below; out holds 3 * (n - 2).
void ComputeFanTriangles(const MeshVertex *corners, int n, bool reversed, MeshVertex *out);

}} // namespace zx::levelmesh

#endif
