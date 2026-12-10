// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

#ifndef ZX_MD2GLCOMMANDS_COMPUTE_H
#define ZX_MD2GLCOMMANDS_COMPUTE_H

#include <cstddef>
#include <vector>

namespace zx { namespace models {

// [MGOOOOOO] One corner of a triangle an MD2 or DMD GL command draws: the frame vertex it stands on and its texture coordinates.
struct GlCommandCorner
{
	int vertex;
	float s, t;
};

// [MGOOOOOO] The triangles a GL command list draws (little-endian words: a corner count, positive for a strip and negative for a fan, then each corner's s, t and vertex, until a zero count), three corners each as OpenGL winds them; empty when a command runs past `size` bytes or names a vertex outside 0 to numVertices - 1.
std::vector<GlCommandCorner> ComputeGlCommandTriangles(const unsigned char *bytes, size_t size, int numVertices);

}} // namespace zx::models

#endif // ZX_MD2GLCOMMANDS_COMPUTE_H
