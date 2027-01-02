// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

// [rc4l] What every key does in a text field, so a field anywhere answers the same ones.
#ifndef ZX_TEXTEDIT_COMPUTE_H
#define ZX_TEXTEDIT_COMPUTE_H

#include "features/menu-widgets/computation/texthistory_compute.h"
#include "features/menu-widgets/computation/textinput_compute.h"

#include <cstddef>
#include <string>

namespace zx
{

// [rc4l] One key event, its code a GK_ value or an ASCII letter of either case (d_gui.h).
struct TextKey
{
	enum class Kind { Other, Press, Repeat, Char };

	Kind kind;
	int code;
	bool ctrl;		// [rc4l] Ctrl, or Cmd on a Mac.
	bool shift;

	TextKey( ) : kind( Kind::Other ), code( 0 ), ctrl( false ), shift( false ) {}
	TextKey( Kind k, int c, bool bCtrl = false, bool bShift = false ) : kind( k ), code( c ), ctrl( bCtrl ), shift( bShift ) {}
};

struct TextRules
{
	size_t maxLength;
	bool digitsOnly;
	bool extended;			// [rc4l] Also takes the characters past 7-bit ASCII, as names do.
	bool leavesLeft;		// [rc4l] Something sits beside the field for an arrow to move on to.
	bool leavesRight;

	explicit TextRules( size_t max ) : maxLength( max ), digitsOnly( false ), extended( false ), leavesLeft( false ), leavesRight( false ) {}
};

// [rc4l] What became of the key: the field's own, a way out for the caller to answer, or never the field's.
enum class FieldKey
{
	Handled,
	Escape,
	Enter,
	Up,
	Down,
	Left,		// [rc4l] The caret ran out of text with a neighbour on that side.
	Right,
	Unclaimed,	// [rc4l] Not a key at all, which above all leaves the mouse to its own path.
};

struct TextClipboard
{
	virtual ~TextClipboard( ) {}
	virtual void Put( const std::string &text ) = 0;
	virtual std::string Get( ) = 0;
};

FieldKey EditText( TextInput &in, TextHistory &history, const TextKey &key, const TextRules &rules, TextClipboard &clipboard );

} // namespace zx

#endif // ZX_TEXTEDIT_COMPUTE_H
