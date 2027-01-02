// [rc4l] Tests for textedit_compute: each key a text field answers, the ways out of it, and what it leaves to others.

#include "gtest/gtest.h"
#include "features/menu-widgets/computation/textedit_compute.h"
#include "d_gui.h"

#include <string>

using namespace zx;

namespace
{

struct FakeClipboard : TextClipboard
{
	std::string held;
	void Put( const std::string &text ) { held = text; }
	std::string Get( ) { return held; }
};

// [rc4l] A field and everything it is edited with.
struct Field
{
	TextInput in;
	TextHistory history;
	TextRules rules;
	FakeClipboard clipboard;

	explicit Field( const std::string &text = "" ) : in( text, text.size( )), rules( 20 ) {}

	FieldKey Send( TextKey::Kind kind, int code, bool ctrl = false, bool shift = false )
	{
		return EditText( in, history, TextKey( kind, code, ctrl, shift ), rules, clipboard );
	}
	FieldKey Press( int code ) { return Send( TextKey::Kind::Press, code ); }
	FieldKey Shift( int code ) { return Send( TextKey::Kind::Press, code, false, true ); }
	FieldKey Ctrl( int code ) { return Send( TextKey::Kind::Press, code, true ); }
	// [rc4l] As the engine sends a letter: its key and then its character.
	void Type( const std::string &text )
	{
		for ( size_t i = 0; i < text.size( ); ++i )
		{
			Press( text[i] );
			Send( TextKey::Kind::Char, static_cast<unsigned char>( text[i] ));
		}
	}
};

} // namespace

TEST( EditText, TypesAndErases )
{
	Field f;
	f.Type( "abc" );
	EXPECT_EQ( "abc", f.in.text );
	EXPECT_EQ( FieldKey::Handled, f.Press( GK_BACKSPACE ));
	EXPECT_EQ( "ab", f.in.text );
	f.Press( GK_HOME );
	f.Press( GK_DEL );
	EXPECT_EQ( "b", f.in.text );
	f.Press( GK_END );
	f.Type( "c" );
	EXPECT_EQ( "bc", f.in.text );
}

TEST( EditText, StopsAtItsLength )
{
	Field f;
	f.rules.maxLength = 3;
	f.Type( "abcdef" );
	EXPECT_EQ( "abc", f.in.text );
}

TEST( EditText, LeavesTheMouseToItsOwnPath )
{
	Field f( "a" );
	EXPECT_EQ( FieldKey::Unclaimed, f.Send( TextKey::Kind::Other, 0 ));
	EXPECT_EQ( FieldKey::Unclaimed, EditText( f.in, f.history, TextKey( ), f.rules, f.clipboard ));
}

TEST( EditText, ADigitsFieldTakesOnlyDigits )
{
	Field f;
	f.rules.digitsOnly = true;
	f.Type( "1a2" );
	EXPECT_EQ( "12", f.in.text );
	f.clipboard.held = "x34\n";
	f.Ctrl( 'v' );
	EXPECT_EQ( "1234", f.in.text );
}

TEST( EditText, NamesTakeAccentedLetters )
{
	Field f;
	f.Type( "\xE9" );
	EXPECT_EQ( "", f.in.text );
	f.rules.extended = true;
	f.Type( "\xE9" );
	EXPECT_EQ( "\xE9", f.in.text );
}

TEST( EditText, SelectsCopiesCutsAndPastes )
{
	Field f( "one two" );
	f.Ctrl( 'C' );
	EXPECT_EQ( "", f.clipboard.held );

	f.Ctrl( 'a' );
	f.Ctrl( 'c' );
	EXPECT_EQ( "one two", f.clipboard.held );
	EXPECT_EQ( "one two", f.in.text );

	f.Ctrl( 'X' );
	EXPECT_EQ( "", f.in.text );
	f.Ctrl( 'x' );
	f.Ctrl( 'V' );
	f.Ctrl( 'v' );
	EXPECT_EQ( "one twoone two", f.in.text );
}

TEST( EditText, ACtrlLetterIsNotTyped )
{
	Field f( "a" );
	EXPECT_EQ( FieldKey::Handled, f.Send( TextKey::Kind::Char, 'v', true ));
	EXPECT_EQ( FieldKey::Handled, f.Ctrl( 'q' ));
	EXPECT_EQ( "a", f.in.text );
}

TEST( EditText, WorksByWords )
{
	Field f( "one two three" );
	f.Ctrl( GK_LEFT );
	EXPECT_EQ( 8u, f.in.caret );
	f.Ctrl( GK_BACKSPACE );
	EXPECT_EQ( "one three", f.in.text );
	f.Ctrl( GK_HOME );
	EXPECT_EQ( 0u, f.in.caret );
	f.Ctrl( GK_DEL );
	EXPECT_EQ( "three", f.in.text );
	f.Ctrl( GK_RIGHT );
	EXPECT_EQ( 5u, f.in.caret );
	f.Ctrl( GK_HOME );
	f.Ctrl( GK_END );
	EXPECT_EQ( 5u, f.in.caret );

	f.Ctrl( 'a' );
	f.Ctrl( GK_DEL );
	EXPECT_EQ( "", f.in.text );
}

TEST( EditText, ShiftSelects )
{
	Field f( "abc" );
	f.Shift( GK_LEFT );
	EXPECT_EQ( "c", SelectedText( f.in ));
	f.Shift( GK_HOME );
	EXPECT_EQ( "abc", SelectedText( f.in ));
	f.Press( GK_HOME );
	f.Shift( GK_END );
	EXPECT_EQ( "abc", SelectedText( f.in ));
}

TEST( EditText, UndoesAndRedoes )
{
	Field f;
	f.Type( "one two" );
	f.Ctrl( 'z' );
	EXPECT_EQ( "one ", f.in.text );
	f.Send( TextKey::Kind::Press, 'Z', true, true );
	EXPECT_EQ( "one two", f.in.text );
	f.Ctrl( 'a' );
	f.Press( GK_BACKSPACE );
	f.Ctrl( 'Z' );
	EXPECT_EQ( "one two", f.in.text );
	f.Ctrl( 'y' );
	EXPECT_EQ( "", f.in.text );
}

TEST( EditText, HandsBackTheWaysOut )
{
	Field f( "abc" );
	EXPECT_EQ( FieldKey::Escape, f.Press( GK_ESCAPE ));
	EXPECT_EQ( FieldKey::Enter, f.Press( GK_RETURN ));
	EXPECT_EQ( FieldKey::Up, f.Press( GK_UP ));
	EXPECT_EQ( FieldKey::Down, f.Press( GK_DOWN ));
	EXPECT_EQ( FieldKey::Handled, f.Press( GK_TAB ));
}

TEST( EditText, AHeldKeyRepeatsButNeverLeavesOrSubmits )
{
	Field f( "ab" );
	f.rules.leavesLeft = true;
	EXPECT_EQ( FieldKey::Handled, f.Send( TextKey::Kind::Repeat, GK_ESCAPE ));
	EXPECT_EQ( FieldKey::Handled, f.Send( TextKey::Kind::Repeat, GK_RETURN ));
	EXPECT_EQ( FieldKey::Handled, f.Send( TextKey::Kind::Repeat, GK_LEFT ));
	EXPECT_EQ( FieldKey::Handled, f.Send( TextKey::Kind::Repeat, GK_LEFT ));
	EXPECT_EQ( FieldKey::Handled, f.Send( TextKey::Kind::Repeat, GK_LEFT ));
	EXPECT_EQ( 0u, f.in.caret );
	EXPECT_EQ( FieldKey::Left, f.Press( GK_LEFT ));
}

TEST( EditText, AnArrowLeavesOnlyTowardsANeighbour )
{
	Field f( "a" );
	EXPECT_EQ( FieldKey::Handled, f.Press( GK_RIGHT ));
	f.rules.leavesRight = true;
	EXPECT_EQ( FieldKey::Right, f.Press( GK_RIGHT ));
	EXPECT_EQ( FieldKey::Handled, f.Press( GK_LEFT ));
	EXPECT_EQ( FieldKey::Handled, f.Press( GK_LEFT ));
}
