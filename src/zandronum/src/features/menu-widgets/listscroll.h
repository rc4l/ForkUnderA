// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

// [rc4l] A menu's list of rows with its scroll bar: the menu owns which row is at the top, and this glides there and answers the bar.
#ifndef ZX_MENU_LISTSCROLL_H
#define ZX_MENU_LISTSCROLL_H

#include "features/menu-widgets/computation/menumotion_compute.h"
#include "features/menu-widgets/computation/rowlist_compute.h"
#include "features/menu-widgets/computation/scrollbar_compute.h"

namespace zx
{

// [rc4l] A bar's width and room from the edge to its right, in menu pixels.
const int kMenuBarWidth = 5;
const int kMenuBarEdge = 4;

class ListScroll
{
public:
	RowList rows;

	ListScroll( ) : mTop( 0 ), mScale( 1 ), mOffset( 0 ), mDragTo( 0 ), mDragging( false ), mLit( false ) {}

	// [rc4l] The rows to scroll, from `top` down in screen pixels, their bar ending before `right` at `scale` pixels to its own.
	void Place( const RowList &list, int top, int right, int scale );

	// [rc4l] Once a frame, before drawing: closes on the row the menu wants at the top.
	void Step( int first );

	// [rc4l] The next Step starts where the list is, for a list that is no longer the same one.
	void Jump( ) { mGlide = Glide( ); }

	int RowY( int row ) const { return mTop + rows.tops[row] - mOffset; }
	bool RowShown( int row ) const { return ( RowY( row ) < mTop + rows.view ) && ( RowY( row ) + rows.rowHeight > mTop ); }
	int RowAt( int y ) const { return ComputeListRowAt( rows, mOffset, y - mTop ); }
	int Top( ) const { return mTop; }

	// [rc4l] One mouse event at a pixel; true when it was the bar's, with the row it leaves at the top in `first`.
	bool Mouse( PointerEvent event, int x, int y, int &first );

	// [rc4l] A white handle in a dark groove, brighter under the mouse; nothing when every row fits.
	void DrawBar( ) const;

private:
	ScrollBarBox mBar;
	Glide mGlide;
	int mTop, mScale, mOffset, mDragTo;
	bool mDragging, mLit;
};

} // namespace zx

#endif // ZX_MENU_LISTSCROLL_H
