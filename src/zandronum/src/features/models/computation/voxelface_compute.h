// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_VOXELFACE_COMPUTE_H
#define ZX_VOXELFACE_COMPUTE_H

namespace zx { namespace models {

// [Doruk-Aksoy] A KVX slab's faces by their backfacecull bit's index: -x, +x, -y, +y, the top (-z) and the bottom (+z).
enum { kVoxelWest, kVoxelEast, kVoxelNorth, kVoxelSouth, kVoxelTop, kVoxelBottom, kVoxelFaces };

// [Doruk-Aksoy] uzdoom@dde25820e MakeSlabPolys: the four corners (x, y, z) of voxel column (x, y)'s face on `side` spanning z0..z1, the top at z0 and the bottom at z1.
void ComputeVoxelSlabFace(int side, int x, int y, int z0, int z1, int corners[4][3]);

// [Doruk-Aksoy] uzdoom@1bddc277e AddFace: the two triangles a face's four corners are drawn as, each an index into those corners, every face wound alike.
void ComputeVoxelFaceTriangles(int out[6]);

// [Doruk-Aksoy] uzdoom@cc617d908 AddFace: where palette entry `col` is read from the 16 by 16 palette skin, the centre of its texel.
void ComputeVoxelPaletteUV(int col, float &u, float &v);

// [MGOOOOOO] Where the palette skin's pixel buffer keeps entry `col` for a translated copy, which reads it by columns (FTexture::CopyTrueColorTranslated): the texel ComputeVoxelPaletteUV reads, column col & 15 and row col / 16.
int ComputeVoxelPaletteColumnMajorIndex(int col);

}} // namespace zx::models

#endif // ZX_VOXELFACE_COMPUTE_H
