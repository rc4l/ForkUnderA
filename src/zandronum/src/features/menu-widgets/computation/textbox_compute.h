// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

// [rc4l] Where a text box's text, caret and selection stand once scrolled, and what the mouse does in it.
#ifndef ZX_TEXTBOX_COMPUTE_H
#define ZX_TEXTBOX_COMPUTE_H

#include "features/menu-widgets/computation/pointerdrag_compute.h"
#include "features/menu-widgets/computation/texthistory_compute.h"
#include "features/menu-widgets/computation/textinput_compute.h"

#include <cstddef>
#include <vector>

namespace zx
{

// [rc4l] Two presses this many menu tics apart are a double click.
const int kTextDoubleClickTics = 15;

// [rc4l] What a text box keeps between frames besides the text itself.
struct TextBoxState
{
	int first;			// [rc4l] The leftmost character shown.
	bool dragging;
	bool entered;		// [rc4l] Pressed or typed in since it got the keyboard.
	bool takeAll;		// [rc4l] The press now down selects everything unless it becomes a drag.
	int clicks;			// [rc4l] How many presses in a row, up to three.
	int clickTime;		// [rc4l] When it was last pressed, in menu tics.
	TextHistory history;

	TextBoxState() : first(0), dragging(false), entered(false), takeAll(false), clicks(0), clickTime(-1000) {}
};

// [rc4l] Measured from where the text starts, in the unit of the edges it came from.
struct TextBoxView
{
	int first;
	int count;			// [rc4l] How many characters fit.
	int caret;
	int selectionLeft;	// [rc4l] Equal to selectionRight with nothing selected in view.
	int selectionRight;

	TextBoxView() : first(0), count(0), caret(0), selectionLeft(0), selectionRight(0) {}
};

// [rc4l] `edges` holds each character's left edge and then the text's right one; the view scrolls from `first` by the least that shows the caret, and never leaves room unused at the end.
TextBoxView ComputeTextBoxView( const std::vector<int> &edges, const TextInput &in, int first, int room );

// [rc4l] The caret position nearest to `x`, measured like the view; left of a scrolled text is the character before it, so a drag there scrolls back.
size_t ComputeTextCharAt( const std::vector<int> &edges, int first, int x );

// [rc4l] One mouse event on a text box: a click into it takes everything, one more puts the caret, two in a row take the word and three everything, a drag selects even past the box; true when it was the box's.
bool StepTextBoxMouse( TextInput &in, TextBoxState &state, PointerEvent event, bool over, size_t at, int now, bool shift );

// [rc4l] Everything taken in a box that a click at `now` opened.
void TakeWholeText( TextInput &in, TextBoxState &state, int now );

// [rc4l] The lines down that the selection and the caret stand on: the text's own, kept inside the box's frame.
struct TextBand
{
	int top, bottom;
};
TextBand ComputeTextBand(int textY, int fontHeight, int boxY, int boxHeight);

} // namespace zx

#endif // ZX_TEXTBOX_COMPUTE_H
