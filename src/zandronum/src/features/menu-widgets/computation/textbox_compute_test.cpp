// [rc4l] Tests for textbox_compute: the view keeps the caret in sight and fills the box, a click finds the nearer side of a character, and presses, double presses and drags select.

#include "gtest/gtest.h"
#include "features/menu-widgets/computation/textbox_compute.h"

#include <string>

using namespace zx;

namespace
{

// [rc4l] Characters ten wide each.
std::vector<int> Tens( int count )
{
	std::vector<int> out;
	for ( int i = 0; i <= count; ++i )
		out.push_back( i * 10 );
	return out;
}

const std::string kTen = "abcdefghij";

} // namespace

TEST( TextBoxView, AShortTextStaysWhereItIs )
{
	const TextBoxView view = ComputeTextBoxView( Tens( 3 ), TextInput( "abc", 2 ), 0, 50 );
	EXPECT_EQ( 0, view.first );
	EXPECT_EQ( 3, view.count );
	EXPECT_EQ( 20, view.caret );
	EXPECT_EQ( view.selectionLeft, view.selectionRight );
}

TEST( TextBoxView, AnEmptyBoxHasItsCaretAtTheStart )
{
	EXPECT_EQ( 0, ComputeTextBoxView( Tens( 0 ), TextInput( ), 7, 50 ).caret );
	EXPECT_EQ( 0, ComputeTextBoxView( std::vector<int>( ), TextInput( ), 7, 50 ).first );
}

TEST( TextBoxView, FollowsTheCaretBothWays )
{
	TextBoxView view = ComputeTextBoxView( Tens( 10 ), TextInput( kTen, 10 ), 0, 45 );
	EXPECT_EQ( 6, view.first );
	EXPECT_EQ( 4, view.count );
	EXPECT_EQ( 40, view.caret );

	// [rc4l] Still in sight, so nothing moves.
	view = ComputeTextBoxView( Tens( 10 ), TextInput( kTen, 7 ), view.first, 45 );
	EXPECT_EQ( 6, view.first );
	EXPECT_EQ( 10, view.caret );

	view = ComputeTextBoxView( Tens( 10 ), TextInput( kTen, 2 ), view.first, 45 );
	EXPECT_EQ( 2, view.first );
	EXPECT_EQ( 0, view.caret );

	view = ComputeTextBoxView( Tens( 10 ), TextInput( kTen, 0 ), view.first, 45 );
	EXPECT_EQ( 0, view.first );
	EXPECT_EQ( 4, view.count );
}

TEST( TextBoxView, FillsTheBoxOnceTheTextGetsShorter )
{
	EXPECT_EQ( 1, ComputeTextBoxView( Tens( 5 ), TextInput( "abcde", 5 ), 4, 45 ).first );
}

TEST( TextBoxView, TheSelectionStopsAtTheBoxsEdges )
{
	const TextBoxView view = ComputeTextBoxView( Tens( 10 ), TextInput( kTen, 10, 0 ), 0, 45 );
	EXPECT_EQ( 0, view.selectionLeft );
	EXPECT_EQ( 40, view.selectionRight );

	const TextBoxView start = ComputeTextBoxView( Tens( 10 ), TextInput( kTen, 1, 3 ), 0, 45 );
	EXPECT_EQ( 10, start.selectionLeft );
	EXPECT_EQ( 30, start.selectionRight );
}

TEST( TextCharAt, FindsTheNearerSideOfACharacter )
{
	EXPECT_EQ( 0u, ComputeTextCharAt( Tens( 3 ), 0, 4 ));
	EXPECT_EQ( 1u, ComputeTextCharAt( Tens( 3 ), 0, 5 ));
	EXPECT_EQ( 3u, ComputeTextCharAt( Tens( 3 ), 0, 500 ));
	EXPECT_EQ( 0u, ComputeTextCharAt( Tens( 3 ), 0, -5 ));
}

TEST( TextCharAt, CountsFromTheCharacterTheBoxIsScrolledTo )
{
	EXPECT_EQ( 4u, ComputeTextCharAt( Tens( 10 ), 4, 2 ));
	EXPECT_EQ( 5u, ComputeTextCharAt( Tens( 10 ), 4, 12 ));
	EXPECT_EQ( 3u, ComputeTextCharAt( Tens( 10 ), 4, -1 ));
	EXPECT_EQ( 0u, ComputeTextCharAt( std::vector<int>( ), 4, 12 ));
}

namespace
{
// [rc4l] A press and its release on one character.
void Click( TextInput &in, TextBoxState &state, size_t at, int now )
{
	StepTextBoxMouse( in, state, PointerEvent::Press, true, at, now, false );
	StepTextBoxMouse( in, state, PointerEvent::Release, true, at, now + 2, false );
}
} // namespace

TEST( TextBoxMouse, AClickIntoTheBoxTakesEverythingAndTheNextPutsTheCaret )
{
	TextInput in( "one two", 0 );
	TextBoxState state;
	Click( in, state, 3, 100 );
	EXPECT_EQ( "one two", SelectedText( in ));
	EXPECT_FALSE( StepTextBoxMouse( in, state, PointerEvent::Move, false, 1, 103, false ));
	EXPECT_EQ( "one two", SelectedText( in ));

	Click( in, state, 3, 200 );
	EXPECT_FALSE( HasSelection( in ));
	EXPECT_EQ( 3u, in.caret );

	// [rc4l] Once it has lost the keyboard, a click is the first again.
	state.entered = false;
	Click( in, state, 3, 300 );
	EXPECT_EQ( "one two", SelectedText( in ));
}

TEST( TextBoxMouse, ADragFromTheFirstPressSelectsOnlyWhatItCrosses )
{
	TextInput in( "one two", 0 );
	TextBoxState state;
	StepTextBoxMouse( in, state, PointerEvent::Press, true, 0, 100, false );
	StepTextBoxMouse( in, state, PointerEvent::Move, true, 3, 101, false );
	StepTextBoxMouse( in, state, PointerEvent::Release, true, 3, 102, false );
	EXPECT_EQ( "one", SelectedText( in ));
}

TEST( TextBoxMouse, ThreeInARowTakeEverythingAndAFourthStartsAgain )
{
	TextInput in( "one two", 0 );
	TextBoxState state;
	state.entered = true;
	Click( in, state, 5, 100 );
	EXPECT_FALSE( HasSelection( in ));
	Click( in, state, 5, 108 );
	EXPECT_EQ( "two", SelectedText( in ));
	Click( in, state, 5, 116 );
	EXPECT_EQ( "one two", SelectedText( in ));
	Click( in, state, 5, 124 );
	EXPECT_FALSE( HasSelection( in ));
}

TEST( TextBoxMouse, AClickThatOpensABoxCountsAsItsFirst )
{
	TextInput in( "one two", 0 );
	TextBoxState state;
	TakeWholeText( in, state, 100 );
	EXPECT_EQ( "one two", SelectedText( in ));
	Click( in, state, 1, 108 );
	EXPECT_EQ( "one", SelectedText( in ));
	Click( in, state, 1, 200 );
	EXPECT_FALSE( HasSelection( in ));
}

TEST( TextBoxMouse, APressPutsTheCaretAndADragSelects )
{
	TextInput in( "one two", 0 );
	TextBoxState state;
	EXPECT_TRUE( StepTextBoxMouse( in, state, PointerEvent::Press, true, 3, 100, false ));
	EXPECT_EQ( 3u, in.caret );
	EXPECT_FALSE( HasSelection( in ));

	// [rc4l] The drag goes on outside the box, which is how a selection reaches the end of the text.
	EXPECT_TRUE( StepTextBoxMouse( in, state, PointerEvent::Move, false, 7, 101, false ));
	EXPECT_EQ( " two", SelectedText( in ));
	EXPECT_TRUE( StepTextBoxMouse( in, state, PointerEvent::Release, false, 7, 102, false ));
	EXPECT_FALSE( state.dragging );
	EXPECT_FALSE( StepTextBoxMouse( in, state, PointerEvent::Move, false, 1, 103, false ));
	EXPECT_EQ( " two", SelectedText( in ));
}

TEST( TextBoxMouse, AShiftPressExtends )
{
	TextInput in( "one two", 1 );
	TextBoxState state;
	StepTextBoxMouse( in, state, PointerEvent::Press, true, 4, 100, true );
	EXPECT_EQ( "ne ", SelectedText( in ));
}

TEST( TextBoxMouse, ASecondPressTakesTheWordAndDoesNotDrag )
{
	TextInput in( "one two", 0 );
	TextBoxState state;
	StepTextBoxMouse( in, state, PointerEvent::Press, true, 5, 100, false );
	StepTextBoxMouse( in, state, PointerEvent::Release, true, 5, 102, false );
	StepTextBoxMouse( in, state, PointerEvent::Press, true, 5, 105, false );
	EXPECT_EQ( "two", SelectedText( in ));
	EXPECT_FALSE( state.dragging );
	StepTextBoxMouse( in, state, PointerEvent::Move, true, 0, 106, false );
	EXPECT_EQ( "two", SelectedText( in ));
}

TEST( TextBoxMouse, APressOutsideEndsALostDragAndIsNotTheBoxs )
{
	TextInput in( "one", 1 );
	TextBoxState state;
	state.dragging = true;
	EXPECT_FALSE( StepTextBoxMouse( in, state, PointerEvent::Press, false, 3, 100, false ));
	EXPECT_FALSE( state.dragging );
	EXPECT_EQ( 1u, in.caret );
	EXPECT_TRUE( StepTextBoxMouse( in, state, PointerEvent::Move, true, 3, 101, false ));
	EXPECT_EQ( 1u, in.caret );
}

TEST(TextBox, KeepsTheSelectionInsideTheFrame)
{
	// [rc4l] An option menu's box: its frame is the line above the text and the eighth line of it.
	const zx::TextBand tight = zx::ComputeTextBand(0, 8, -1, 9);
	EXPECT_EQ(0, tight.top);
	EXPECT_EQ(7, tight.bottom);

	const zx::TextBand roomy = zx::ComputeTextBand(10, 8, 4, 20);
	EXPECT_EQ(9, roomy.top);
	EXPECT_EQ(18, roomy.bottom);
}
