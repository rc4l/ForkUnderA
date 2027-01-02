// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/menu-widgets/scrollglide.h"

#include "features/menu-widgets/menurate.h"
#include "i_system.h"

#include <algorithm>

namespace zx
{

namespace
{

// [rc4l] A list not drawn for this long has been away, and comes back where it was left.
const unsigned kAwayMs = 250;

} // namespace

void ScrollGlide::Step( int scroll, int most, double step, int view, bool dragging )
{
	const unsigned now = I_MSTime( );
	if (( step != mStep ) || ( now - mGlide.last > kAwayMs ))
		mGlide = Glide( );

	mStep = step;
	mGlide.shown = std::min( mGlide.shown, most * step );
	const int rest = static_cast<int>( scroll * step + 0.5 );
	mShown = StepGlide( mGlide, dragging ? mDragTo : rest, now, view, !dragging && MenuPressed( ));
	mShift = rest - mShown;
}

bool ScrollGlide::Mouse( const ScrollBarBox &bar, PointerEvent event, int x, int y, int &scroll, bool &dragging )
{
	const ScrollBarBox fine = ComputePixelBar( bar, mStep );
	if ( !dragging )
		mDragTo = mShown;
	if ( !StepScrollBar( fine, event, x, y, mDragTo, dragging ))
		return false;

	if ( ScrollBarShown( fine ))
		scroll = std::min( bar.maxFirst, static_cast<int>( mDragTo / mStep + 0.5 ));
	return true;
}

} // namespace zx
