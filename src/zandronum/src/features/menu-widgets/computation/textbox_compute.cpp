// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/menu-widgets/computation/textbox_compute.h"

#include <algorithm>

namespace zx
{

namespace
{

int Within( int value, int low, int high )
{
	return std::max( low, std::min( value, high ));
}

int LastOf( const std::vector<int> &edges )
{
	return std::max( 0, static_cast<int>( edges.size( )) - 1 );
}

} // namespace

TextBoxView ComputeTextBoxView( const std::vector<int> &edges, const TextInput &in, int first, int room )
{
	TextBoxView out;
	const int last = LastOf( edges );
	if ( last == 0 )
		return out;

	const int caret = Within( static_cast<int>( in.caret ), 0, last );
	first = Within( first, 0, caret );
	while (( first < caret ) && ( edges[caret] - edges[first] > room ))
		++first;
	while (( first > 0 ) && ( edges[last] - edges[first - 1] <= room ))
		--first;

	int end = first;
	while (( end < last ) && ( edges[end + 1] - edges[first] <= room ))
		++end;

	out.first = first;
	out.count = end - first;
	out.caret = edges[caret] - edges[first];
	out.selectionLeft = edges[Within( static_cast<int>( SelectionStart( in )), first, end )] - edges[first];
	out.selectionRight = edges[Within( static_cast<int>( SelectionEnd( in )), first, end )] - edges[first];
	return out;
}

size_t ComputeTextCharAt( const std::vector<int> &edges, int first, int x )
{
	const int last = LastOf( edges );
	first = Within( first, 0, last );
	if (( x < 0 ) && ( first > 0 ))
		return static_cast<size_t>( first - 1 );

	// [rc4l] Half-way across a character is where the nearer side changes.
	for ( int i = first; i < last; ++i )
	{
		if ( 2 * x < ( edges[i] - edges[first] ) + ( edges[i + 1] - edges[first] ))
			return static_cast<size_t>( i );
	}
	return static_cast<size_t>( last );
}

bool StepTextBoxMouse( TextInput &in, TextBoxState &state, PointerEvent event, bool over, size_t at, int now, bool shift )
{
	const DragOutcome drag = StepDrag( state.dragging, event );
	state.dragging = drag.dragging;

	if ( drag.consumed )
	{
		in = SetCaret( in, at, true );
		return true;
	}

	if ( !over || ( event != PointerEvent::Press ))
		return over;

	EndTextRun( state.history );
	const bool bDouble = ( now - state.clickTime ) < kTextDoubleClickTics;
	state.clickTime = now;

	// [rc4l] No drag after the second press, which would undo what it just selected.
	if ( bDouble )
		in = SelectWordOrAll( in, at );
	else
		in = SetCaret( in, at, shift );
	state.dragging = !bDouble && BeginDrag( );
	return true;
}

TextBand ComputeTextBand(int textY, int fontHeight, int boxY, int boxHeight)
{
	TextBand band;
	band.top = std::max(textY - 1, boxY + 1);
	band.bottom = std::min(textY + fontHeight, boxY + boxHeight - 1);
	return band;
}

} // namespace zx
