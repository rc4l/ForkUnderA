// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/menu-widgets/computation/scrollbar_compute.h"

namespace zx
{

int ComputeThumbHeight(int trackHeight, int visible, int total, int minThumb)
{
	if (trackHeight <= 0)
		return 0;
	if ((total <= 0) || (visible <= 0) || (total <= visible))
		return trackHeight;					// everything fits; a full thumb says so

	int thumb = (trackHeight * visible) / total;

	if (thumb < minThumb)
		thumb = minThumb;
	if (thumb > trackHeight)
		thumb = trackHeight;

	return thumb;
}

int ComputeThumbTop(int trackHeight, int thumbHeight, int first, int maxFirst)
{
	// The thumb travels over what is left of the track after its own body. Dividing by the track
	// height instead is wrong by exactly one thumb at the bottom.
	const int travel = trackHeight - thumbHeight;
	if ((travel <= 0) || (maxFirst <= 0))
		return 0;

	int clamped = first;
	if (clamped < 0)
		clamped = 0;
	if (clamped > maxFirst)
		clamped = maxFirst;

	return (travel * clamped) / maxFirst;
}

int ComputeFirstFromPointer(int pointerOffset, int trackHeight, int thumbHeight, int maxFirst)
{
	if (maxFirst <= 0)
		return 0;

	const int travel = trackHeight - thumbHeight;
	if (travel <= 0)
		return 0;						// the thumb fills the track; there is nowhere to go

	// Centre the thumb on the pointer rather than starting it there, which is what grabbing a
	// scrollbar does everywhere else. Without this every click undershoots by half a thumb.
	int top = pointerOffset - (thumbHeight / 2);
	if (top < 0)
		top = 0;
	if (top > travel)
		top = travel;

	// Rounded rather than truncated: at the very bottom of the track a truncating divide lands one
	// row short of the end, so the last row can never be reached by dragging.
	return ((top * maxFirst) + (travel / 2)) / travel;
}

bool ScrollBarShown(const ScrollBarBox &box)
{
	return (box.height > 0) && (box.visible > 0) && (box.total > box.visible) && (box.maxFirst > 0);
}

ScrollThumb ComputeScrollThumb(const ScrollBarBox &box, int first)
{
	ScrollThumb out;
	out.height = ComputeThumbHeight(box.height, box.visible, box.total, box.minThumb);
	out.top = ComputeThumbTop(box.height, out.height, first, box.maxFirst);
	return out;
}

ScrollBarBox ComputePixelBar(const ScrollBarBox &box, double step)
{
	ScrollBarBox out = box;
	out.maxFirst = static_cast<int>(box.maxFirst * step + 0.5);
	return out;
}

bool OverScrollBar(const ScrollBarBox &box, int x, int y)
{
	return ScrollBarShown(box) && (x >= box.left - box.slack) && (x < box.left + box.width + box.slack) &&
		(y >= box.top) && (y < box.top + box.height);
}

bool StepScrollBar(const ScrollBarBox &box, PointerEvent event, int x, int y, int &first, bool &dragging)
{
	const DragOutcome drag = StepDrag(dragging, event);
	const bool bTaken = (event == PointerEvent::Press) && OverScrollBar(box, x, y);
	dragging = bTaken || drag.dragging;

	// [rc4l] The list may shrink to fit while the bar is held, which leaves nothing to scroll but keeps the grab.
	if ((bTaken || drag.consumed) && ScrollBarShown(box))
		first = ComputeFirstFromPointer(y - box.top, box.height, ComputeScrollThumb(box, first).height, box.maxFirst);

	return bTaken || drag.consumed;
}

} // namespace zx
