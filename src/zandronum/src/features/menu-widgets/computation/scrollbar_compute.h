// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

// [rc4l] Scrollbar geometry: where the thumb goes, how big it is, and what a click on the track means.
//
// Three numbers that have to agree, and did not. The drawing worked out a thumb height and the mouse
// code did not -- it mapped the pointer straight down the whole track -- so clicking anywhere but the
// very top jumped somewhere else entirely, and the error grew with the thumb. With half the list
// visible the thumb is half the track and the click lands about half a page out, which reads as the
// bar simply not working.
//
// The rule the mapping has to respect: the thumb TRAVELS over (track - thumb), not over the track.
// Its top runs from 0 to (track - thumb), because the rest of the track is the thumb's own body. Any
// mapping that divides by the track height instead is wrong by exactly one thumb, every time.
//
// And a click positions the thumb's CENTRE at the pointer, not its top -- grab the middle of a
// scrollbar anywhere and that is what happens. Mapping to the top makes every click feel like it
// undershoots by half a thumb, which is the other half of the same bug.
//
// Both draw and hit-test go through these, so they cannot disagree again.
//
// Header-pure by the features/ rules -- no engine types.

#ifndef ZX_SCROLLBAR_COMPUTE_H
#define ZX_SCROLLBAR_COMPUTE_H

#include "features/menu-widgets/computation/pointerdrag_compute.h"

namespace zx
{

// Height of the thumb for a list showing `visible` of `total`, never below `minThumb` and never
// larger than the track. A proportional thumb on a list of hundreds rounds to nothing, and a bar
// whose thumb has vanished looks broken rather than full.
int ComputeThumbHeight(int trackHeight, int visible, int total, int minThumb);

// Offset of the thumb's top within the track, for a window starting at row `first`. `maxFirst` is
// the largest that can be, i.e. total - visible.
int ComputeThumbTop(int trackHeight, int thumbHeight, int first, int maxFirst);

// The row the window should start at when the pointer is `pointerOffset` down the track. The inverse
// of ComputeThumbTop, centred: the thumb's middle lands under the pointer. Clamped to [0, maxFirst],
// so dragging past either end of the track pins rather than running away.
int ComputeFirstFromPointer(int pointerOffset, int trackHeight, int thumbHeight, int maxFirst);

// [rc4l] A bar on screen, in pixels, over a list of `total` showing `visible` in a unit of its own; `maxFirst` is the furthest `first` goes, which may be in another.
struct ScrollBarBox
{
	int left, top, width, height;
	int slack;			// [rc4l] How far to either side of the bar a press still takes it.
	int visible, total, maxFirst;
	int minThumb;

	ScrollBarBox() : left(0), top(0), width(0), height(0), slack(0), visible(0), total(0), maxFirst(0), minThumb(0) {}
};

struct ScrollThumb
{
	int top, height;	// [rc4l] `top` from the top of the track.
};

// [rc4l] Whether there is anything to scroll, and so a bar at all.
bool ScrollBarShown(const ScrollBarBox &box);

ScrollThumb ComputeScrollThumb(const ScrollBarBox &box, int first);

// [rc4l] The same bar for a position counted in pixels, `step` of them to one of its own.
ScrollBarBox ComputePixelBar(const ScrollBarBox &box, double step);

bool OverScrollBar(const ScrollBarBox &box, int x, int y);

// [rc4l] One mouse event on a bar: a press takes it, moves follow however far the pointer strays and the release lets go; true when it was the bar's.
bool StepScrollBar(const ScrollBarBox &box, PointerEvent event, int x, int y, int &first, bool &dragging);

} // namespace zx

#endif // ZX_SCROLLBAR_COMPUTE_H
