// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/models/computation/voxelface_compute.h"

#include <gtest/gtest.h>

using namespace zx::models;

namespace {

// [Doruk-Aksoy] The way out of a voxel through each face, z growing downwards as KVX columns do.
const int kOutward[kVoxelFaces][3] = { { -1, 0, 0 }, { 1, 0, 0 }, { 0, -1, 0 }, { 0, 1, 0 }, { 0, 0, -1 }, { 0, 0, 1 } };

// [Doruk-Aksoy] The triangle's normal (b - a) x (c - a) along the face's way out.
int Facing(const int a[3], const int b[3], const int c[3], const int out[3])
{
	const int e[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] }, f[3] = { c[0] - a[0], c[1] - a[1], c[2] - a[2] };
	const int n[3] = { e[1] * f[2] - e[2] * f[1], e[2] * f[0] - e[0] * f[2], e[0] * f[1] - e[1] * f[0] };
	return n[0] * out[0] + n[1] * out[1] + n[2] * out[2];
}

} // namespace

// [Doruk-Aksoy] Every triangle of all six faces turns the same way to the outside, which back-face culling and UZDoom's look need; the -y and +y faces and every second triangle once turned the other way.
TEST(VoxelFace, EveryTriangleIsWoundAlike)
{
	int tri[6];
	ComputeVoxelFaceTriangles(tri);
	for (int side = 0; side < kVoxelFaces; side++)
	{
		int c[4][3];
		ComputeVoxelSlabFace(side, 3, 5, 2, 6, c);
		for (int t = 0; t < 2; t++)
			EXPECT_LT(Facing(c[tri[t * 3]], c[tri[t * 3 + 1]], c[tri[t * 3 + 2]], kOutward[side]), 0) << "side " << side << " triangle " << t;
	}
}

// [Doruk-Aksoy] Each face lies on its own side of the column (x 3-4, y 5-6), its sides spanning z 2-6, the top at 2 and the bottom at 6.
TEST(VoxelFace, FacesLieOnTheColumnsSides)
{
	const int plane[kVoxelFaces][2] = { { 0, 3 }, { 0, 4 }, { 1, 5 }, { 1, 6 }, { 2, 2 }, { 2, 6 } };
	for (int side = 0; side < kVoxelFaces; side++)
	{
		int c[4][3];
		ComputeVoxelSlabFace(side, 3, 5, 2, 6, c);
		for (int i = 0; i < 4; i++)
		{
			EXPECT_EQ(plane[side][1], c[i][plane[side][0]]) << "side " << side << " corner " << i;
			EXPECT_TRUE(c[i][0] == 3 || c[i][0] == 4);
			EXPECT_TRUE(c[i][1] == 5 || c[i][1] == 6);
			EXPECT_TRUE(c[i][2] == 2 || c[i][2] == 6);
		}
	}
}

// [Doruk-Aksoy] Entry 0 reads the first texel's centre, entry 255 the last's, and entry 18 the third across in the second row.
TEST(VoxelFace, PaletteEntriesReadTexelCentres)
{
	float u, v;
	ComputeVoxelPaletteUV(0, u, v);
	EXPECT_FLOAT_EQ(0.5f / 16.f, u);
	EXPECT_FLOAT_EQ(0.5f / 16.f, v);
	ComputeVoxelPaletteUV(255, u, v);
	EXPECT_FLOAT_EQ(15.5f / 16.f, u);
	EXPECT_FLOAT_EQ(15.5f / 16.f, v);
	ComputeVoxelPaletteUV(18, u, v);
	EXPECT_FLOAT_EQ(2.5f / 16.f, u);
	EXPECT_FLOAT_EQ(1.5f / 16.f, v);
}

namespace {

// [MGOOOOOO] The buffer index a translated copy reads for the texel entry `col`'s UV names (FTexture::CopyTrueColorTranslated steps Height per column and 1 per row).
int TranslatedReadIndex(int col)
{
	float u, v;
	ComputeVoxelPaletteUV(col, u, v);
	return (int)(u * 16.f) * 16 + (int)(v * 16.f);
}

} // namespace

// [MGOOOOOO] Every entry filled at its column-major index is read back by a translated copy at the texel its UV names.
TEST(VoxelFace, TranslatedCopyReadsEachEntryAtItsUV)
{
	unsigned char pixels[256] = {};
	for (int col = 0; col < 256; col++)
		pixels[ComputeVoxelPaletteColumnMajorIndex(col)] = (unsigned char)col;
	for (int col = 0; col < 256; col++)
		EXPECT_EQ(col, pixels[TranslatedReadIndex(col)]) << col;
}

// [MGOOOOOO] Filled in entry order, as GetPixels did, entry 0x58's texel was read from entry 0x85 (MM8BDM's grey concrete drew dark green), and only the diagonal read its own.
TEST(VoxelFace, EntryOrderFillSwappedTheHexDigits)
{
	EXPECT_EQ(0x85, TranslatedReadIndex(0x58));
	EXPECT_EQ(0x10, TranslatedReadIndex(0x01));
	EXPECT_EQ(0x33, TranslatedReadIndex(0x33));
	EXPECT_EQ(0x85, ComputeVoxelPaletteColumnMajorIndex(0x58));
	EXPECT_EQ(0x10, ComputeVoxelPaletteColumnMajorIndex(0x01));
	EXPECT_EQ(0, ComputeVoxelPaletteColumnMajorIndex(0));
	EXPECT_EQ(255, ComputeVoxelPaletteColumnMajorIndex(255));
}
