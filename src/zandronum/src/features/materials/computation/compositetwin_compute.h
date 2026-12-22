// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Which TEXTURES composites draw the very same picture, so their materials share one picture and one GPU texture.

#ifndef ZX_COMPOSITETWIN_COMPUTE_H
#define ZX_COMPOSITETWIN_COMPUTE_H

#include <cstddef>
#include <cstdint>
#include <vector>

namespace zx { namespace materials {

// [Doruk-Aksoy] One part of a composite as its pixels depend on it: the picture, its translation, where it lands, its rotation, copy style, blend and alpha.
struct CompositePart
{
	const void *texture;
	const void *translation;
	int originX, originY;
	int rotate, op;
	uint32_t blend;
	int alpha;
};

// [Doruk-Aksoy] A composite's size, its use (which decides how it is upscaled), whether it may share at all, and its parts in drawing order.
struct CompositeShape
{
	int width, height;
	int use;
	bool shareable;
	std::vector<CompositePart> parts;
};

// [Doruk-Aksoy] For each composite, the index of the first earlier shareable one identical to it in size, use and every part, else -1.
std::vector<int> ComputeCompositeTwins(const std::vector<CompositeShape> &shapes);

}} // namespace zx::materials

#endif
