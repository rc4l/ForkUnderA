// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/menu-widgets/listscroll.h"

#include "features/menu-widgets/menupicture.h"
#include "features/menu-widgets/menurate.h"
#include "i_system.h"

namespace zx
{

void ListScroll::Place( const RowList &list, int top, int right, int scale )
{
	rows = list;
	mTop = top;
	mScale = scale;

	mBar.width = kMenuBarWidth * scale;
	mBar.left = right - kMenuBarEdge * scale - mBar.width;
	mBar.top = top;
	mBar.height = list.view - 2 * scale;
	mBar.slack = kMenuBarEdge * scale;
	mBar.visible = list.view;
	mBar.total = list.tops.back( );
	mBar.maxFirst = ComputeListMaxOffset( list );
	mBar.minThumb = 10 * scale;
}

void ListScroll::Step( int first )
{
	// [rc4l] While it is dragged the list sits exactly where the handle says, between rows too.
	mOffset = StepGlide( mGlide, mDragging ? mDragTo : ComputeListOffset( rows, first ), I_MSTime( ), rows.view, !mDragging && MenuPressed( ));
}

bool ListScroll::Mouse( PointerEvent event, int x, int y, int &first )
{
	mLit = ScrollBarShown( mBar ) && OverScrollBar( mBar, x, y );
	if ( !StepScrollBar( mBar, event, x, y, mDragTo, mDragging ))
		return mLit;

	first = ComputeListFirstAt( rows, mDragTo );
	return true;
}

void ListScroll::DrawBar( ) const
{
	if ( !ScrollBarShown( mBar ))
		return;

	const ScrollThumb thumb = ComputeScrollThumb( mBar, mOffset );
	DrawMenuPicture( "fua_scrb", mBar.left, mBar.top, mBar.width, mBar.height, 1, 1, mScale );
	DrawMenuPicture(( mLit || mDragging ) ? "fua_scrl" : "fua_scrh", mBar.left, mBar.top + thumb.top, mBar.width, thumb.height, 1, 1, mScale );
}

} // namespace zx
