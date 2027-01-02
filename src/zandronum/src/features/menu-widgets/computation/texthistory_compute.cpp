// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/menu-widgets/computation/texthistory_compute.h"

namespace zx
{

namespace
{

void DropIfForeign( TextHistory &history, const std::string &text )
{
	if ( history.seen != text )
		history = TextHistory( );
}

// [rc4l] A typed letter after a space starts a word, so undo takes words back one at a time.
bool StartsWord( const TextInput &before, const TextInput &after )
{
	return ( before.caret > 0 ) && ( before.text[before.caret - 1] == ' ' ) && ( after.text[after.caret - 1] != ' ' );
}

TextInput Travel( TextHistory &history, std::vector<TextInput> &from, std::vector<TextInput> &to, const TextInput &now )
{
	history.typing = false;
	if ( from.empty( ))
		return now;

	const TextInput out = from.back( );
	from.pop_back( );
	to.push_back( now );
	history.seen = out.text;
	return out;
}

} // namespace

void RecordTextEdit( TextHistory &history, const TextInput &before, const TextInput &after, bool typed )
{
	if ( before.text == after.text )
		return;

	DropIfForeign( history, before.text );

	const bool bJoins = typed && history.typing && !HasSelection( before ) && !StartsWord( before, after );
	if ( !bJoins )
	{
		history.undo.push_back( before );
		if ( history.undo.size( ) > kTextHistoryMax )
			history.undo.erase( history.undo.begin( ));
	}

	history.redo.clear( );
	history.typing = typed;
	history.seen = after.text;
}

void EndTextRun( TextHistory &history )
{
	history.typing = false;
}

TextInput UndoText( TextHistory &history, const TextInput &now )
{
	DropIfForeign( history, now.text );
	return Travel( history, history.undo, history.redo, now );
}

TextInput RedoText( TextHistory &history, const TextInput &now )
{
	DropIfForeign( history, now.text );
	return Travel( history, history.redo, history.undo, now );
}

} // namespace zx
