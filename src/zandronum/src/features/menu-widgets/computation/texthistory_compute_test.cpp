// [rc4l] Tests for texthistory_compute: undo takes typing back a word at a time and everything else one act at a time, redo brings it forward, and a text set from outside starts afresh.

#include "gtest/gtest.h"
#include "features/menu-widgets/computation/texthistory_compute.h"

#include <string>

using namespace zx;

namespace
{

void Type( TextInput &in, TextHistory &history, const std::string &text )
{
	for ( size_t i = 0; i < text.size( ); ++i )
	{
		const TextInput before = in;
		in = InsertChar( in, text[i], 200 );
		RecordTextEdit( history, before, in, true );
	}
}

} // namespace

TEST( TextHistory, TakesTypingBackAWordAtATime )
{
	TextInput in;
	TextHistory history;
	Type( in, history, "one two" );

	in = UndoText( history, in );
	EXPECT_EQ( "one ", in.text );
	in = UndoText( history, in );
	EXPECT_EQ( "", in.text );
	in = UndoText( history, in );
	EXPECT_EQ( "", in.text );

	in = RedoText( history, in );
	in = RedoText( history, in );
	EXPECT_EQ( "one two", in.text );
	in = RedoText( history, in );
	EXPECT_EQ( "one two", in.text );
}

TEST( TextHistory, EachOtherEditIsItsOwnStep )
{
	TextInput in;
	TextHistory history;
	Type( in, history, "abc" );

	TextInput before = in;
	in = Backspace( in );
	RecordTextEdit( history, before, in, false );
	before = in;
	in = Backspace( in );
	RecordTextEdit( history, before, in, false );
	EXPECT_EQ( "a", in.text );

	in = UndoText( history, in );
	EXPECT_EQ( "ab", in.text );
	in = UndoText( history, in );
	EXPECT_EQ( "abc", in.text );
}

TEST( TextHistory, MovingTheCaretOrTypingOverASelectionStartsAStep )
{
	TextInput in;
	TextHistory history;
	Type( in, history, "ab" );
	EndTextRun( history );
	Type( in, history, "cd" );
	EXPECT_EQ( "ab", UndoText( history, in ).text );

	in = SelectAll( TextInput( "ab", 2 ));
	history = TextHistory( );
	history.seen = "ab";
	history.typing = true;
	Type( in, history, "x" );
	in = UndoText( history, in );
	EXPECT_EQ( "ab", in.text );
	EXPECT_TRUE( HasSelection( in ));
}

TEST( TextHistory, AnEditAfterUndoDropsWhatWasUndone )
{
	TextInput in;
	TextHistory history;
	Type( in, history, "one two" );
	in = UndoText( history, in );
	Type( in, history, "x" );
	EXPECT_EQ( "one x", RedoText( history, in ).text );
}

TEST( TextHistory, ATextSetFromOutsideStartsAfresh )
{
	TextInput in;
	TextHistory history;
	Type( in, history, "one" );

	in = TextInput( "other", 5 );
	EXPECT_EQ( "other", UndoText( history, in ).text );
	Type( in, history, "s" );
	EXPECT_EQ( "other", UndoText( history, in ).text );
}

TEST( TextHistory, NothingChangedIsNoStep )
{
	TextHistory history;
	RecordTextEdit( history, TextInput( "a", 1 ), TextInput( "a", 0 ), false );
	EXPECT_TRUE( history.undo.empty( ));
}

TEST( TextHistory, KeepsTheNewestSteps )
{
	TextInput in;
	TextHistory history;
	for ( size_t i = 0; i < kTextHistoryMax + 5; ++i )
	{
		Type( in, history, "x" );
		EndTextRun( history );
	}
	EXPECT_EQ( kTextHistoryMax, history.undo.size( ));
	EXPECT_EQ( "xxxxx", history.undo.front( ).text );
}
