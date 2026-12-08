// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/models/computation/voxelface_compute.h"

namespace zx { namespace models {

void ComputeVoxelSlabFace(int side, int x, int y, int z0, int z1, int corners[4][3])
{
	// [Doruk-Aksoy] Each face as x, y offsets of its four corners and which of z0 and z1 each stands at, in MakeSlabPolys's argument order.
	static const int kFaces[kVoxelFaces][4][3] = {
		{ { 0, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, { 0, 1, 1 } },
		{ { 1, 1, 0 }, { 1, 0, 0 }, { 1, 1, 1 }, { 1, 0, 1 } },
		{ { 1, 0, 0 }, { 0, 0, 0 }, { 1, 0, 1 }, { 0, 0, 1 } },
		{ { 0, 1, 0 }, { 1, 1, 0 }, { 0, 1, 1 }, { 1, 1, 1 } },
		{ { 0, 0, 0 }, { 1, 0, 0 }, { 0, 1, 0 }, { 1, 1, 0 } },
		{ { 1, 0, 1 }, { 0, 0, 1 }, { 1, 1, 1 }, { 0, 1, 1 } },
	};
	for (int i = 0; i < 4; i++)
	{
		corners[i][0] = x + kFaces[side][i][0];
		corners[i][1] = y + kFaces[side][i][1];
		corners[i][2] = kFaces[side][i][2] ? z1 : z0;
	}
}

void ComputeVoxelFaceTriangles(int out[6])
{
	static const int kTriangles[6] = { 0, 1, 2, 1, 3, 2 };
	for (int i = 0; i < 6; i++) out[i] = kTriangles[i];
}

void ComputeVoxelPaletteUV(int col, float &u, float &v)
{
	u = ((col & 15) + 0.5f) / 16.f;
	v = ((col / 16) + 0.5f) / 16.f;
}

int ComputeVoxelPaletteColumnMajorIndex(int col)
{
	return (col & 15) * 16 + col / 16;
}

}} // namespace zx::models
