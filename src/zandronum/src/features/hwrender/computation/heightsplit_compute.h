// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Whether a translucent floor or ceiling has to split the translucent pass at its height, or its place by distance already has it right against everything seen through or in front of it.

#ifndef ZX_HEIGHTSPLIT_COMPUTE_H
#define ZX_HEIGHTSPLIT_COMPUTE_H

#include "features/hwrender/computation/flatplane_compute.h"

#include <cstddef>
#include <vector>

namespace zx { namespace hwrender {

// [Doruk-Aksoy] The line an upright draw stands on, from one end to the other.
struct BlendLine { float x1, y1, x2, y2; };

// [rc4l] A translucent draw's height span, and whether it is a piece of the level (a sprite never splits the order).
// [Doruk-Aksoy] With whether it may be cut at a height, as an upright sprite or wall may, and the ground it stands over.
struct BlendSpan
{
	float lo, hi;
	bool  surface;
	bool  cuts = false;
	FlatFootprint area = { 0.f, 0.f, 0.f, 0.f };
	float dist = 0.f;      // [Doruk-Aksoy] its squared distance, which the pass sorts by
	bool  lined = false;   // [Doruk-Aksoy] whether it stands on `line`, as an upright sprite or wall does
	bool  wall = false;    // [Doruk-Aksoy] whether ComputeWallOrder places what it covers
	bool  apart = false;   // [Doruk-Aksoy] drawn in a stage of its own (a mark, a weapon), so nothing is ordered against it
	BlendLine line = { 0.f, 0.f, 0.f, 0.f };
	// [Doruk-Aksoy] A plane's own corners, each stride floats after the last with the map's x first and its y third, or NULL for its whole ground.
	const float *corners = nullptr;
	unsigned cornerCount = 0, stride = 0;
};

// [Doruk-Aksoy] The eye on the map and its height.
struct BlendEye { float x, y, z; };

// [Doruk-Aksoy] What of the view a draw takes up: the directions to its two sides, or all of it for one the eye is over, beside or close against.
struct BlendView { float ax, ay, bx, by; bool all; };
BlendView ComputeBlendView(const BlendSpan &s, const BlendEye &eye);

// [Doruk-Aksoy] Whether two draws can lie behind one another on the screen, by the view alone.
bool ComputeViewsMeet(const BlendView &a, const BlendView &b);

// [Doruk-Aksoy] Which of a plane and a draw is nearer on the map: 1 the plane, -1 the draw, 0 when the draw stands across or over the plane's ground.
int ComputeNearerOfPlane(const BlendSpan &plane, const BlendSpan &s, const BlendEye &eye);

// [Doruk-Aksoy] Whether spans[plane], a flat level plane, is drawn the wrong way round against spans[i] when both go by distance (and by the walls, ComputeWallOrder), so its height has to split the order.
// [Doruk-Aksoy] Of two planes it is the one farther from the eye's height that splits, as one of them is enough.
bool ComputePlaneNeedsSplit(const BlendSpan *spans, const BlendView *views, int plane, int i, const BlendEye &eye);

// [Doruk-Aksoy] Whether the planes, all at one height, have to split the order of n spans; true once `pairs`, how many pairs may still be looked at, runs out.
bool ComputeHeightSplits(const BlendSpan *spans, const BlendView *views, int n, const std::vector<int> &planes, const BlendEye &eye, size_t &pairs);

}} // namespace zx::hwrender

#endif // ZX_HEIGHTSPLIT_COMPUTE_H
