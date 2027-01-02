// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

// [rc4l] Smooth scrolling for a list that keeps its own position in steps: it stays where it is, and is drawn and clicked some pixels off while it gets there.
#ifndef ZX_MENU_SCROLLGLIDE_H
#define ZX_MENU_SCROLLGLIDE_H

#include "features/menu-widgets/computation/menumotion_compute.h"
#include "features/menu-widgets/computation/scrollbar_compute.h"

namespace zx
{

class ScrollGlide
{
public:
	ScrollGlide( ) : mStep( 1.0 ), mShown( 0 ), mShift( 0 ), mDragTo( 0 ) {}

	// [rc4l] Once a frame, before drawing: closes on `scroll` of the `most` it may be, each of its steps `step` pixels, in a view `view` pixels high.
	void Step( int scroll, int most, double step, int view, bool dragging );

	// [rc4l] The next Step starts where the list is, for a list that is no longer the same one.
	void Jump( ) { mGlide = Glide( ); mShift = 0; }

	// [rc4l] How far below where it rests the list is drawn now.
	int Shift( ) const { return mShift; }

	RowSpan Rows( int scroll, int visible, int total ) const { return ComputeShiftedRows( scroll, visible, total, mShift, mStep ); }

	// [rc4l] A bar that counts the list's own steps, and where its thumb is now.
	ScrollThumb Thumb( const ScrollBarBox &bar ) const { return ComputeScrollThumb( ComputePixelBar( bar, mStep ), mShown ); }

	// [rc4l] StepScrollBar for that bar, with the list between two steps while it is held.
	bool Mouse( const ScrollBarBox &bar, PointerEvent event, int x, int y, int &scroll, bool &dragging );

private:
	Glide mGlide;
	double mStep;
	int mShown, mShift, mDragTo;
};

} // namespace zx

#endif // ZX_MENU_SCROLLGLIDE_H
