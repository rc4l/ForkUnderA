// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/menu-widgets/computation/textedit_compute.h"

#include "d_gui.h"

namespace zx
{

namespace
{

bool IsDigit( int ch )
{
	return ( ch >= '0' ) && ( ch <= '9' );
}

std::string DigitsOf( const std::string &text )
{
	std::string out;
	for ( size_t i = 0; i < text.size( ); ++i )
	{
		if ( IsDigit( text[i] ))
			out += text[i];
	}
	return out;
}

int Upper( int code )
{
	return (( code >= 'a' ) && ( code <= 'z' )) ? ( code - 'a' + 'A' ) : code;
}

// [rc4l] The word on one side of the caret, or the selection when there is one.
TextInput DeleteWord( const TextInput &in, bool forward )
{
	return DeleteSelection( HasSelection( in ) ? in : MoveWord( in, forward, true ));
}

TextInput Chord( const TextInput &in, TextHistory &history, const TextKey &key, const TextRules &rules, TextClipboard &clipboard )
{
	switch ( Upper( key.code ))
	{
	case 'A':			return SelectAll( in );
	case 'Y':			return RedoText( history, in );
	case 'Z':			return key.shift ? RedoText( history, in ) : UndoText( history, in );
	case GK_LEFT:		return MoveWord( in, false, key.shift );
	case GK_RIGHT:		return MoveWord( in, true, key.shift );
	case GK_HOME:		return CaretHome( in, key.shift );
	case GK_END:		return CaretEnd( in, key.shift );
	case GK_BACKSPACE:	return DeleteWord( in, false );
	case GK_DEL:		return DeleteWord( in, true );

	case 'C':
	case 'X':
		if ( !HasSelection( in ))
			return in;
		clipboard.Put( SelectedText( in ));
		return ( Upper( key.code ) == 'X' ) ? DeleteSelection( in ) : in;

	case 'V':
		{
			const std::string pasted = clipboard.Get( );
			return InsertText( in, rules.digitsOnly ? DigitsOf( pasted ) : pasted, rules.maxLength, rules.extended );
		}

	// [rc4l] Swallowed, since a chord the field has no use for is still not a menu shortcut.
	default:			return in;
	}
}

bool IsHistoryChord( const TextKey &key )
{
	const int code = Upper( key.code );
	return key.ctrl && (( code == 'Z' ) || ( code == 'Y' ));
}

} // namespace

FieldKey EditText( TextInput &in, TextHistory &history, const TextKey &key, const TextRules &rules, TextClipboard &clipboard )
{
	if ( key.kind == TextKey::Kind::Other )
		return FieldKey::Unclaimed;

	const TextInput before = NormaliseInput( in );
	const bool bRepeat = ( key.kind == TextKey::Kind::Repeat );

	if ( key.kind == TextKey::Kind::Char )
	{
		// [rc4l] Ctrl and a letter arrives as a character too on some layouts, and is a command rather than text.
		if ( !key.ctrl && ( !rules.digitsOnly || IsDigit( key.code )))
			in = InsertChar( in, key.code, rules.maxLength, rules.extended );
		RecordTextEdit( history, before, in, true );
		return FieldKey::Handled;
	}

	if ( key.ctrl )
	{
		in = Chord( before, history, key, rules, clipboard );
	}
	else switch ( key.code )
	{
	// [rc4l] Leaving and submitting are decisions, which a held key must not make twice.
	case GK_ESCAPE:		return bRepeat ? FieldKey::Handled : FieldKey::Escape;
	case GK_RETURN:		return bRepeat ? FieldKey::Handled : FieldKey::Enter;
	case GK_UP:			return FieldKey::Up;
	case GK_DOWN:		return FieldKey::Down;
	case GK_BACKSPACE:	in = Backspace( before ); break;
	case GK_DEL:		in = DeleteForward( before ); break;
	case GK_HOME:		in = CaretHome( before, key.shift ); break;
	case GK_END:		in = CaretEnd( before, key.shift ); break;

	case GK_LEFT:
	case GK_RIGHT:
		{
			// [rc4l] The caret has the arrow until it runs out of text, and a held one stops there rather than sliding out of the box.
			const bool bRight = ( key.code == GK_RIGHT );
			if ( ArrowLeavesField( before, bRight, !bRepeat && ( bRight ? rules.leavesRight : rules.leavesLeft ), key.shift ))
				return bRight ? FieldKey::Right : FieldKey::Left;
			in = MoveCaret( before, bRight ? 1 : -1, key.shift );
			break;
		}

	// [rc4l] A letter's key press comes ahead of its character, so it must not end the run of typing.
	default:			return FieldKey::Handled;
	}

	if ( !IsHistoryChord( key ))
	{
		EndTextRun( history );
		RecordTextEdit( history, before, in, false );
	}
	return FieldKey::Handled;
}

} // namespace zx
