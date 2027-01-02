// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/draw2d/computation/cliprect_compute.h"

#include <algorithm>

namespace zx
{

ClipRect ComputeClipRect(int x, int y, int w, int h, int canvasWidth, int canvasHeight)
{
	ClipRect out;
	out.left = std::max(0, std::min(x, canvasWidth));
	out.top = std::max(0, std::min(y, canvasHeight));
	out.right = std::max(out.left, std::min(x + w, canvasWidth));
	out.bottom = std::max(out.top, std::min(y + h, canvasHeight));
	out.set = true;
	return out;
}

ClipRect ComputeClipWithin(const ClipRect &outer, const ClipRect &inner)
{
	ClipRect out = inner;
	if (!CutToClip(outer, out.left, out.top, out.right, out.bottom))
	{
		out.right = out.left;
		out.bottom = out.top;
	}
	return out;
}

bool CutToClip(const ClipRect &clip, int &left, int &top, int &right, int &bottom)
{
	if (clip.set)
	{
		left = std::max(left, clip.left);
		top = std::max(top, clip.top);
		right = std::min(right, clip.right);
		bottom = std::min(bottom, clip.bottom);
	}
	return (left < right) && (top < bottom);
}

bool CutFillToClip(const ClipRect &clip, int &left, int &top, int &right, int &bottom)
{
	top += clip.shift;
	bottom += clip.shift;
	return CutToClip(clip, left, top, right, bottom);
}

bool CutPictureToClip(const ClipRect &clip, int canvasHeight, int &left, int &top, int &right, int &bottom)
{
	if (top > 0)
		top += clip.shift;
	if (bottom < canvasHeight)
		bottom += clip.shift;
	return CutToClip(clip, left, top, right, bottom);
}

} // namespace zx
