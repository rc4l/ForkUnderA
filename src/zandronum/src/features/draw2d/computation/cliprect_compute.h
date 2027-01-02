// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

// [rc4l] The part of a canvas drawing is kept to, as UZDoom's F2DDrawer::SetClipRect keeps it, and how far what is drawn there is moved.
#ifndef ZX_CLIPRECT_COMPUTE_H
#define ZX_CLIPRECT_COMPUTE_H

namespace zx
{

// [rc4l] Edges in pixels, right and bottom past the last one; nothing is cut until it is set.
struct ClipRect
{
	int left, top, right, bottom;
	int shift;		// [rc4l] Pixels down that everything is moved before it is cut, for a list on its way to a row.
	bool set;

	ClipRect() : left(0), top(0), right(0), bottom(0), shift(0), set(false) {}
};

// [rc4l] A clip of this box, brought inside a canvas of this size.
ClipRect ComputeClipRect(int x, int y, int w, int h, int canvasWidth, int canvasHeight);

// [rc4l] The part of `inner` that is in `outer` too, with its own shift.
ClipRect ComputeClipWithin(const ClipRect &outer, const ClipRect &inner);

// [rc4l] Cuts a rectangle's edges to the clip; false when nothing of it is left.
bool CutToClip(const ClipRect &clip, int &left, int &top, int &right, int &bottom);

// [rc4l] The same for a fill, which is moved by the shift first.
bool CutFillToClip(const ClipRect &clip, int &left, int &top, int &right, int &bottom);

// [rc4l] The same for the edges a picture is kept to, which move only where they are not the canvas's own.
bool CutPictureToClip(const ClipRect &clip, int canvasHeight, int &left, int &top, int &right, int &bottom);

} // namespace zx

#endif // ZX_CLIPRECT_COMPUTE_H
