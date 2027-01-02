/*
** menuinput.cpp
** The string input code
**
**---------------------------------------------------------------------------
** Copyright 2001-2010 Randy Heit
** Copyright 2010 Christoph Oelckers
** All rights reserved.
**
** Redistribution and use in source and binary forms, with or without
** modification, are permitted provided that the following conditions
** are met:
**
** 1. Redistributions of source code must retain the above copyright
**    notice, this list of conditions and the following disclaimer.
** 2. Redistributions in binary form must reproduce the above copyright
**    notice, this list of conditions and the following disclaimer in the
**    documentation and/or other materials provided with the distribution.
** 3. The name of the author may not be used to endorse or promote products
**    derived from this software without specific prior written permission.
**
** THIS SOFTWARE IS PROVIDED BY THE AUTHOR ``AS IS'' AND ANY EXPRESS OR
** IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
** OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
** IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR ANY DIRECT, INDIRECT,
** INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT
** NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
** DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
** THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
** (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
** THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
**---------------------------------------------------------------------------
**
*/

#include "menu/menu.h"
#include "v_video.h"
#include "c_cvars.h"
#include "d_event.h"
#include "d_gui.h"
#include "v_font.h"
#include "v_palette.h"
// [TP] New #includes
#include "v_text.h"

IMPLEMENT_ABSTRACT_CLASS(DTextEnterMenu)

#define INPUTGRID_WIDTH		13
#define INPUTGRID_HEIGHT	5

// Heretic and Hexen do not, by default, come with glyphs for all of these
// characters. Oh well. Doom and Strife do.
static const char InputGridChars[INPUTGRID_WIDTH * INPUTGRID_HEIGHT] =
	"ABCDEFGHIJKLM"
	"NOPQRSTUVWXYZ"
	"0123456789+-="
	".,!?@'\":;[]()"
	"<>^#$%&*/_ \b";


CVAR(Bool, m_showinputgrid, false, CVAR_ARCHIVE|CVAR_GLOBALCONFIG)

//=============================================================================
//
//
//
//=============================================================================

// [TP] Added allowcolors
DTextEnterMenu::DTextEnterMenu(DMenu *parent, char *textbuffer, int maxlen, int sizemode, bool showgrid, bool allowcolors)
: DMenu(parent), mPlace(SmallFont, CR_WHITE)
{
	mEnterString = textbuffer;
	mEnterSize = maxlen;
	mInput = zx::CaretEnd(zx::TextInput(textbuffer, 0), false);
	mInPlace = false;
	mSizeMode = sizemode;
	mInputGridOkay = showgrid || m_showinputgrid;
	if (!mInput.text.empty())
	{
		InputGridX = INPUTGRID_WIDTH - 1;
		InputGridY = INPUTGRID_HEIGHT - 1;
	}
	else
	{
		// If we are naming a new save, don't start the cursor on "end".
		InputGridX = 0;
		InputGridY = 0;
	}
	AllowColors = allowcolors; // [TP]
	mBox.entered = true;
}

//=============================================================================
//
//
//
//=============================================================================

bool DTextEnterMenu::TranslateKeyboardEvents()
{
	return mInputGridOkay; 
}

//=============================================================================
//
//
//
//=============================================================================

void DTextEnterMenu::EditInPlace(bool selected)
{
	mInPlace = true;
	if (selected) zx::TakeWholeText(mInput, mBox, static_cast<int>(MenuTime));
}

void DTextEnterMenu::TakeWhole(const char *buffer)
{
	if (!Editing(buffer))
		return;
	DTextEnterMenu *const menu = static_cast<DTextEnterMenu *>(CurrentMenu);
	zx::TakeWholeText(menu->mInput, menu->mBox, static_cast<int>(MenuTime));
}

void DTextEnterMenu::PressAt(const std::shared_ptr<const zx::TextSurface> &surface, const zx::TextBoxPlace &place, int x, int y)
{
	mSurface = surface;
	mPlace = place;
	mBox.entered = false;
	zx::TextBoxMouse(*mSurface, mPlace, mInput, mBox, zx::PointerEventOf(MOUSE_Click), x, y, false);
	// [rc4l] The press went to the menu behind, and without this its release would be dropped.
	SetCapture();
}

//=============================================================================
//
//
//
//=============================================================================

zx::TextRules DTextEnterMenu::Rules() const
{
	// [rc4l] A save's name takes nothing more once it is as wide as its list.
	const bool full = mSizeMode == 1 && (size_t)SmallFont->StringWidth(mEnterString) >= (mEnterSize-1)*8;
	zx::TextRules rules(full ? mInput.text.size() : mEnterSize - 1);
	rules.extended = true;
	return rules;
}

void DTextEnterMenu::InputChanged()
{
	mysnprintf(mEnterString, mEnterSize, "%s", mInput.text.c_str());
}

//=============================================================================
//
// [rc4l] Closes the menu and hands the text to its owner; false when there is none to hand over.
//
//=============================================================================

bool DTextEnterMenu::Finish()
{
	const bool empty = mEnterString[0] == 0;
	if (empty && !mInPlace)
		return false;

	// [TP] If we allow color codes, colorize the string now.
	if (AllowColors)
		V_ColorizeString(mEnterString);

	DMenu *parent = mParentMenu;
	Close();
	parent->MenuEvent(empty ? MKEY_Abort : MKEY_Input, false);
	return true;
}

//=============================================================================
//
//
//
//=============================================================================

bool DTextEnterMenu::Editing(const char *buffer)
{
	return CurrentMenu != NULL && CurrentMenu->IsKindOf(RUNTIME_CLASS(DTextEnterMenu)) &&
		static_cast<DTextEnterMenu *>(CurrentMenu)->mEnterString == buffer;
}

void DTextEnterMenu::DrawEntry(const char *buffer, const std::shared_ptr<const zx::TextSurface> &surface, const zx::TextBoxPlace &place)
{
	if (!Editing(buffer))
		return;

	DTextEnterMenu *const menu = static_cast<DTextEnterMenu *>(CurrentMenu);
	menu->mSurface = surface;
	menu->mPlace = place;
	zx::DrawTextBox(*surface, place, menu->mInput, menu->mBox, true);
}

void DTextEnterMenu::DrawMenuEntry(const char *buffer, int x, int y, int width, zx::MenuBoxLook look, bool optionscale)
{
	const int scale = optionscale ? CleanXfac_1 : CleanXfac;
	const int room = (screen->GetWidth() - x) / scale - 3;
	width = MIN(room, MAX(width, SmallFont->StringWidth(buffer) + 2 * zx::kMenuBoxSide));
	zx::DrawMenuBox(look, x - zx::kMenuBoxSide * scale, y, width * scale, scale);
	DrawEntry(buffer, std::make_shared<zx::CleanTextSurface>(x, y, optionscale), zx::MenuBoxPlace(width));
}

//=============================================================================
//
//
//
//=============================================================================

bool DTextEnterMenu::Responder(event_t *ev)
{
	if (ev->type == EV_GUI_Event)
	{
		if (ev->subtype == EV_GUI_Char) mInputGridOkay = false;

		switch (zx::EditTextEvent(mInput, mBox, ev, Rules()))
		{
		case zx::FieldKey::Unclaimed:
			break;

		case zx::FieldKey::Escape:
		{
			DMenu *parent = mParentMenu;
			Close();
			parent->MenuEvent(MKEY_Abort, false);
			return true;
		}

		case zx::FieldKey::Enter:
			Finish();
			return true;

		default:
			InputChanged();
			return true;
		}
	}
	return Super::Responder(ev);
}

//=============================================================================
//
//
//
//=============================================================================

bool DTextEnterMenu::MouseEvent(int type, int x, int y)
{
	if (mSurface != NULL && zx::TextBoxMouse(*mSurface, mPlace, mInput, mBox, zx::PointerEventOf(type), x, y, false))
		return true;

	if (!mInputGridOkay)
	{
		// [rc4l] Not when the back button took the press, which is handed on as one above the screen.
		if (mInPlace && type == MOUSE_Click && y >= 0)
		{
			Finish();
			return false;
		}
		return Super::MouseEvent(type, x, y);
	}

	const int cell_width = 18 * CleanXfac;
	const int cell_height = 12 * CleanYfac;
	const int screen_y = screen->GetHeight() - INPUTGRID_HEIGHT * cell_height;
	const int screen_x = (screen->GetWidth() - INPUTGRID_WIDTH * cell_width) / 2;

	if (x >= screen_x && x < screen_x + INPUTGRID_WIDTH * cell_width && y >= screen_y)
	{
		InputGridX = (x - screen_x) / cell_width;
		InputGridY = (y - screen_y) / cell_height;
		if (type == DMenu::MOUSE_Release)
		{
			if (MenuEvent(MKEY_Enter, true))
			{
				S_Sound (CHAN_VOICE | CHAN_UI, "menu/choose", snd_menuvolume, ATTN_NONE);
				if (m_use_mouse == 2) InputGridX = InputGridY = -1;
				return true;
			}
		}
	}
	else
	{
		InputGridX = InputGridY = -1;
	}
	return Super::MouseEvent(type, x, y);
}


		
//=============================================================================
//
//
//
//=============================================================================

bool DTextEnterMenu::MenuEvent (int key, bool fromcontroller)
{
	if (key == MKEY_Back)
	{
		mParentMenu->MenuEvent(MKEY_Abort, false);
		return Super::MenuEvent(key, fromcontroller);
	}
	if (fromcontroller)
	{
		mInputGridOkay = true;
	}

	if (mInputGridOkay)
	{
		int ch;

		if (InputGridX == -1 || InputGridY == -1)
		{
			InputGridX = InputGridY = 0;
		}
		switch (key)
		{
		case MKEY_Down:
			InputGridY = (InputGridY + 1) % INPUTGRID_HEIGHT;
			return true;

		case MKEY_Up:
			InputGridY = (InputGridY + INPUTGRID_HEIGHT - 1) % INPUTGRID_HEIGHT;
			return true;

		case MKEY_Right:
			InputGridX = (InputGridX + 1) % INPUTGRID_WIDTH;
			return true;

		case MKEY_Left:
			InputGridX = (InputGridX + INPUTGRID_WIDTH - 1) % INPUTGRID_WIDTH;
			return true;

		case MKEY_Clear:
			mInput = zx::Backspace(mInput);
			InputChanged();
			return true;

		case MKEY_Enter:
			assert(unsigned(InputGridX) < INPUTGRID_WIDTH && unsigned(InputGridY) < INPUTGRID_HEIGHT);
			if (mInputGridOkay)
			{
				ch = InputGridChars[InputGridX + InputGridY * INPUTGRID_WIDTH];
				if (ch == 0)			// end
				{
					Finish();
					return true;
				}
				else if (ch == '\b')	// bs
				{
					mInput = zx::Backspace(mInput);
				}
				else
				{
					mInput = zx::InsertChar(mInput, ch, Rules().maxLength);
				}
				InputChanged();
			}
			return true;

		default:
			break;	// Keep GCC quiet
		}
	}
	return false;
}

//=============================================================================
//
//
//
//=============================================================================

void DTextEnterMenu::Drawer ()
{
	mParentMenu->Drawer();
	if (mInputGridOkay)
	{
		const int cell_width = 18 * CleanXfac;
		const int cell_height = 12 * CleanYfac;
		const int top_padding = cell_height / 2 - SmallFont->GetHeight() * CleanYfac / 2;

		// Darken the background behind the character grid.
		// Unless we frame it with a border, I think it looks better to extend the
		// background across the full width of the screen.
		screen->Dim(0, 0.8f,
			0 /*screen->GetWidth()/2 - 13 * cell_width / 2*/,
			screen->GetHeight() - INPUTGRID_HEIGHT * cell_height,
			screen->GetWidth() /*13 * cell_width*/,
			INPUTGRID_HEIGHT * cell_height);

		if (InputGridX >= 0 && InputGridY >= 0)
		{
			// Highlight the background behind the selected character.
			screen->Dim(MAKERGB(255,248,220), 0.6f,
				InputGridX * cell_width - INPUTGRID_WIDTH * cell_width / 2 + screen->GetWidth() / 2,
				InputGridY * cell_height - INPUTGRID_HEIGHT * cell_height + screen->GetHeight(),
				cell_width, cell_height);
		}

		for (int y = 0; y < INPUTGRID_HEIGHT; ++y)
		{
			const int yy = y * cell_height - INPUTGRID_HEIGHT * cell_height + screen->GetHeight();
			for (int x = 0; x < INPUTGRID_WIDTH; ++x)
			{
				int width;
				const int xx = x * cell_width - INPUTGRID_WIDTH * cell_width / 2 + screen->GetWidth() / 2;
				const int ch = InputGridChars[y * INPUTGRID_WIDTH + x];
				FTexture *pic = SmallFont->GetChar(ch, &width);
				EColorRange color;
				FRemapTable *remap;

				// The highlighted character is yellow; the rest are dark gray.
				color = (x == InputGridX && y == InputGridY) ? CR_YELLOW : CR_DARKGRAY;
				remap = SmallFont->GetColorTranslation(color);

				if (pic != NULL)
				{
					// Draw a normal character.
					screen->DrawTexture(pic, xx + cell_width/2 - width*CleanXfac/2, yy + top_padding,
						DTA_Translation, remap,
						DTA_CleanNoMove, true,
						TAG_DONE);
				}
				else if (ch == ' ')
				{
					// Draw the space as a box outline. We also draw it 50% wider than it really is.
					const int x1 = xx + cell_width/2 - width * CleanXfac * 3 / 4;
					const int x2 = x1 + width * 3 * CleanXfac / 2;
					const int y1 = yy + top_padding;
					const int y2 = y1 + SmallFont->GetHeight() * CleanYfac;
					const int palentry = remap->Remap[remap->NumEntries*2/3];
					const uint32 palcolor = remap->Palette[remap->NumEntries*2/3];
					screen->Clear(x1, y1, x2, y1+CleanYfac, palentry, palcolor);	// top
					screen->Clear(x1, y2, x2, y2+CleanYfac, palentry, palcolor);	// bottom
					screen->Clear(x1, y1+CleanYfac, x1+CleanXfac, y2, palentry, palcolor);	// left
					screen->Clear(x2-CleanXfac, y1+CleanYfac, x2, y2, palentry, palcolor);	// right
				}
				else if (ch == '\b' || ch == 0)
				{
					// Draw the backspace and end "characters".
					const char *const str = ch == '\b' ? "BS" : "ED";
					screen->DrawText(SmallFont, color,
						xx + cell_width/2 - SmallFont->StringWidth(str)*CleanXfac/2,
						yy + top_padding, str, DTA_CleanNoMove, true, TAG_DONE);
				}
			}
		}
	}
	Super::Drawer();
}