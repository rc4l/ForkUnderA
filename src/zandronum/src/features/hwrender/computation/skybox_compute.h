// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] A GLDEFS skybox's cube as UZDoom's FSkyVertexBuffer::RenderBox draws it (UZDoom's hw_skydome.cpp), in the sky shader's space: +/-128 with Y up.

#ifndef ZX_SKYBOX_COMPUTE_H
#define ZX_SKYBOX_COMPUTE_H

namespace zx { namespace hwrender {

// [rc4l] One cube corner and its face texture coordinates.
struct SkyBoxCorner { float x, y, z, u, v; };
// [rc4l] A run of corners drawn with one face texture: the skybox's faces[face], from corner first, count corners.
struct SkyBoxRun { int face, first, count; };

// [rc4l] Six quads of two triangles each, the most any skybox draws.
const int kSkyBoxMaxCorners = 36;
const int kSkyBoxMaxRuns = 6;

// [rc4l] The cube as triangle lists: four walls of their own (sixFace) or one texture wrapped around all four, then the top (V flipped by fliptop) and the bottom, every height divided by stretch as RenderBox's scale(1, 1/stretch, 1) keeps the cube true under the map's pixel stretch; fills corners and runs, returns the run count.
int ComputeSkyBoxGeometry(bool sixFace, bool flipTop, float stretch, SkyBoxCorner *corners, int *cornerCount, SkyBoxRun *runs);

}} // namespace zx::hwrender

#endif
