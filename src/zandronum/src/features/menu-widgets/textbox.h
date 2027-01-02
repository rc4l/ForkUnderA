// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

// [rc4l] A one-line text box for any menu: the caller owns the text and draws the box, and this does the rest.
#ifndef ZX_MENU_TEXTBOX_H
#define ZX_MENU_TEXTBOX_H

#include "features/menu-widgets/computation/textbox_compute.h"
#include "features/menu-widgets/computation/textedit_compute.h"

class FFont;
struct event_t;

namespace zx
{

// [rc4l] What a text box is drawn on: the menu's own units and colours.
class TextSurface
{
public:
	virtual ~TextSurface( ) {}

	// [rc4l] A place across or down in the menu's units, in screen pixels.
	virtual int X( int unit ) const = 0;
	virtual int Y( int unit ) const = 0;

	virtual void Text( FFont *font, int color, int x, int y, const char *text ) const = 0;

	// [rc4l] The selection behind the text, and the caret, in screen pixels.
	virtual void Band( int x, int y, int w, int h ) const = 0;
	virtual void Caret( int x, int y, int w, int h ) const = 0;
};

// [rc4l] A surface in clean units from a pixel origin, at the scale option menus use or the larger one of the other menus, with a grey band behind what is selected.
class CleanTextSurface : public TextSurface
{
public:
	CleanTextSurface( int left, int top, bool optionScale );

	int X( int unit ) const { return mLeft + unit * mScaleX; }
	int Y( int unit ) const { return mTop + unit * mScaleY; }
	void Text( FFont *font, int color, int x, int y, const char *text ) const;
	void Band( int x, int y, int w, int h ) const;
	void Caret( int x, int y, int w, int h ) const;

private:
	int mLeft, mTop, mScaleX, mScaleY;
	bool mOptionScale;
};

// [rc4l] Where a text box is, in its surface's units; the text sits at textX, textY and has `room` across.
struct TextBoxPlace
{
	FFont *font;
	int color;
	int x, y, w, h;
	int textX, textY, room;
	bool masked;		// [rc4l] Drawn as asterisks, as a password is.
	bool selection;		// [rc4l] Whether what is selected shows.
	bool codes;			// [rc4l] Colour codes stand in grey and colour what follows them.

	TextBoxPlace( FFont *f, int c ) : font( f ), color( c ), x( 0 ), y( 0 ), w( 0 ), h( 0 ), textX( 0 ), textY( 0 ), room( 0 ), masked( false ), selection( true ), codes( false ) {}
};

void DrawTextBox( const TextSurface &surface, const TextBoxPlace &place, const TextInput &in, TextBoxState &state, bool focused );

// [rc4l] One mouse event at a pixel; true when it was the box's.
bool TextBoxMouse( const TextSurface &surface, const TextBoxPlace &place, TextInput &in, TextBoxState &state, PointerEvent event, int px, int py, bool shift );

// [rc4l] One GUI event, with the system's clipboard.
FieldKey EditTextEvent( TextInput &in, TextBoxState &state, const event_t *ev, const TextRules &rules );

// [rc4l] A menu's mouse event (DMenu::MOUSE_*) in the widgets' terms.
PointerEvent PointerEventOf( int type );

} // namespace zx

#endif // ZX_MENU_TEXTBOX_H
