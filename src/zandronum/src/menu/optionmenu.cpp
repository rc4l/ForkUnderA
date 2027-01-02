/*
** optionmenu.cpp
** Handler class for the option menus and associated items
**
**---------------------------------------------------------------------------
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

#include <map>
#include <string>
#include <vector>
#include "v_video.h"
#include "v_font.h"
#include "cmdlib.h"
#include "gstrings.h"
#include "g_level.h"
#include "gi.h"
#include "v_palette.h"
#include "d_gui.h"
#include "d_event.h"
#include "c_dispatch.h"
#include "c_console.h"
#include "c_cvars.h"
#include "c_bind.h"
#include "gameconfigfile.h"
#include "menu/menu.h"
#include "menu/optionindent_compute.h"   // [rc4l] where the values start
#include "features/menu-widgets/textbox.h"   // [rc4l] PointerEventOf
#include "features/global-header/computation/globalheader_compute.h" // [rc4l] where the top row is
#include "features/global-header/zx_globalheader.h"                  // [rc4l] how far the bar pushes menus down
// [TP] New #includes
#include "cl_main.h"


//=============================================================================
//
// Draws a string in the console font, scaled to the 8x8 cells
// used by the default console font.
//
//=============================================================================

void M_DrawConText (int color, int x, int y, const char *str)
{
	screen->DrawText (ConFont, color, x, y, str,
		DTA_CellX, 8 * CleanXfac_1,
		DTA_CellY, 8 * CleanYfac_1,
		TAG_DONE);
}


IMPLEMENT_CLASS(DOptionMenu)

//=============================================================================
//
//
//
//=============================================================================

DOptionMenu::DOptionMenu(DMenu *parent, FOptionMenuDescriptor *desc)
: DMenu(parent)
{
	mFocusControl = NULL;
	Init(parent, desc);
}

//=============================================================================
//
//
//
//=============================================================================

void DOptionMenu::Init(DMenu *parent, FOptionMenuDescriptor *desc)
{
	mParentMenu = parent;
	GC::WriteBarrier(this, parent);
	mDesc = desc;
	if (mDesc != NULL && mDesc->mSelectedItem == -1) mDesc->mSelectedItem = FirstSelectable();

}

//=============================================================================
//
//
//
//=============================================================================

// [rc4l] Up off the first reachable row hands the keyboard to the global tab bar.
//
// Asked of the same unit the list menus use, rather than compared against FirstSelectable(), so
// there is one answer to "where is the top" and not two that can drift.
bool DOptionMenu::AtTopRow()
{
	if (mDesc == NULL)
		return false;

	TArray<bool> selectable;
	for (unsigned i = 0; i < mDesc->mItems.Size(); ++i)
		selectable.Push(mDesc->mItems[i]->Selectable());

	return zx::CursorAtTopRow(selectable.Size() > 0 ? &selectable[0] : NULL,
		static_cast<int>(selectable.Size()), mDesc->mSelectedItem);
}

//=============================================================================
//
//
//
//=============================================================================

int DOptionMenu::FirstSelectable()
{
	if (mDesc != NULL)
	{
		// Go down to the first selectable item
		int i = -1;
		do
		{
			i++;
		}
		while (i < (int)mDesc->mItems.Size() && !mDesc->mItems[i]->Selectable());
		if (i>=0 && i < (int)mDesc->mItems.Size()) return i;
	}
	return -1;
}

//=============================================================================
//
//
//
//=============================================================================

FOptionMenuItem *DOptionMenu::GetItem(FName name)
{
	for(unsigned i=0;i<mDesc->mItems.Size(); i++)
	{
		FName nm = mDesc->mItems[i]->GetAction(NULL);
		if (nm == name) return mDesc->mItems[i];
	}
	return NULL;
}

//=============================================================================
//
//
//
//=============================================================================

int DOptionMenu::FixedRows() const
{
	return clamp<int>(mDesc->mScrollTop, 0, mDesc->mItems.Size());
}

int DOptionMenu::FixedRowTop(int row)
{
	const int fixed = FixedRows();
	int y = mDesc->mDrawTop + row * zx::OptionRowHeight();
	for (int i = 0; i <= row && i < fixed; ++i)
		y += RowGap(i);
	if (row == fixed) y += HeadGap();
	return y * CleanYfac_1;
}

//=============================================================================
//
// [rc4l] Where every row goes, worked out from what the menu holds now.
//
//=============================================================================

void DOptionMenu::LayoutRows()
{
	int top = mDesc->mPosition;
	if (top <= 0)
	{
		top = -top;
		if (BigFont && mDesc->mTitle.IsNotEmpty()) top += BigFont->GetHeight();
	}
	mDesc->mDrawTop = top;

	const int rowheight = zx::OptionRowHeight() * CleanYfac_1;
	const int fixed = FixedRows();
	const int listtop = FixedRowTop(fixed);
	const int lastrow = screen->GetHeight() - SmallFont->GetHeight() * CleanYfac_1;
	const int shown = MAX(1, (lastrow - listtop) / rowheight + 1);

	std::vector<int> gaps;
	for (unsigned i = fixed; i < mDesc->mItems.Size(); ++i)
		gaps.push_back(RowGap(i) * CleanYfac_1);

	mScroll.Place(zx::ComputeRowList(gaps, rowheight, shown * rowheight), listtop, screen->GetWidth(), CleanXfac_1);
	mDesc->mScrollPos = clamp(mDesc->mScrollPos, 0, zx::ComputeListMaxFirst(mScroll.rows));
}

//=============================================================================
//
// [rc4l] The item at a pixel down the screen, or -1.
//
//=============================================================================

int DOptionMenu::RowAtPixel(int y)
{
	const int row = mScroll.RowAt(y), fixed = FixedRows();
	if (row >= 0) return row + fixed;

	for (int i = 0; i < fixed; ++i)
	{
		const int top = FixedRowTop(i);
		if (y >= top && y < top + zx::OptionRowHeight() * CleanYfac_1) return i;
	}
	return -1;
}

//=============================================================================
//
// [rc4l] The first selectable item from this one on, a step at a time, or -1.
//
//=============================================================================

int DOptionMenu::SelectableFrom(int row, int step) const
{
	while (row >= 0 && row < (int)mDesc->mItems.Size())
	{
		if (mDesc->mItems[row]->Selectable()) return row;
		row += step;
	}
	return -1;
}

//=============================================================================
//
// [rc4l] Scrolls as little as shows the chosen item, its headings and a row either side.
//
//=============================================================================

void DOptionMenu::RevealSelected()
{
	const int fixed = FixedRows(), chosen = mDesc->mSelectedItem;
	if (chosen < 0) return;
	if (chosen < fixed)
	{
		mDesc->mScrollPos = 0;
		return;
	}

	int above = MAX(chosen - 1, 0);
	while (above > fixed && !mDesc->mItems[above]->Selectable() && !mDesc->mItems[above - 1]->Selectable()) --above;
	if (SelectableFrom(fixed, 1) == chosen) above = fixed;
	const int below = (SelectableFrom(chosen + 1, 1) < 0) ? mDesc->mItems.Size() - 1 : chosen + 1;

	int first = zx::ComputeListReveal(mScroll.rows, mDesc->mScrollPos, below - fixed, below - fixed);
	mDesc->mScrollPos = zx::ComputeListReveal(mScroll.rows, first, above - fixed, chosen - fixed);
}

//=============================================================================
//
// [rc4l] A page down (1) or up (-1), then to the last item or the first once there is nothing more to scroll.
//
//=============================================================================

void DOptionMenu::Page(int direction)
{
	const int first = zx::ComputeListPage(mScroll.rows, mDesc->mScrollPos, direction);
	const bool scrolled = (first != mDesc->mScrollPos);
	mDesc->mScrollPos = first;
	if (mDesc->mSelectedItem == -1) return;

	int chosen = -1;
	if (scrolled) chosen = SelectableFrom(FixedRows() + first, 1);
	if (chosen < 0) chosen = (direction > 0) ? SelectableFrom(mDesc->mItems.Size() - 1, -1) : FirstSelectable();
	if (chosen >= 0) mDesc->mSelectedItem = chosen;
}

//=============================================================================
//
//
//
//=============================================================================

bool DOptionMenu::Responder (event_t *ev)
{
	if (ev->type == EV_GUI_Event && (ev->subtype == EV_GUI_WheelUp || ev->subtype == EV_GUI_WheelDown))
	{
		LayoutRows();
		mDesc->mScrollPos = clamp(mDesc->mScrollPos + (ev->subtype == EV_GUI_WheelUp ? -2 : 2), 0, zx::ComputeListMaxFirst(mScroll.rows));
		return true;
	}
	return Super::Responder(ev);
}

//=============================================================================
//
//
//
//=============================================================================

bool DOptionMenu::MenuEvent (int mkey, bool fromcontroller)
{
	int startedAt = mDesc->mSelectedItem;
	LayoutRows();

	switch (mkey)
	{
	case MKEY_Up:
	case MKEY_Down:
		if (startedAt == -1)
		{
			// [rc4l] The first one in view, so a scrolled list stays where it is.
			mDesc->mSelectedItem = (mDesc->mScrollPos > 0) ? SelectableFrom(FixedRows() + mDesc->mScrollPos, 1) : FirstSelectable();
		}
		else
		{
			const int rows = mDesc->mItems.Size();
			do
			{
				mDesc->mSelectedItem = (mDesc->mSelectedItem + (mkey == MKEY_Up ? rows - 1 : 1)) % rows;
			}
			while (!mDesc->mItems[mDesc->mSelectedItem]->Selectable() && mDesc->mSelectedItem != startedAt);
		}
		RevealSelected();
		break;

	case MKEY_PageUp:
		Page(-1);
		break;

	case MKEY_PageDown:
		Page(1);
		break;

	case MKEY_Enter:
		if (mDesc->mSelectedItem >= 0 && mDesc->mItems[mDesc->mSelectedItem]->Activate()) 
		{
			return true;
		}
		// fall through to default
	default:
		if (mDesc->mSelectedItem >= 0 && 
			mDesc->mItems[mDesc->mSelectedItem]->MenuEvent(mkey, fromcontroller)) return true;
		return Super::MenuEvent(mkey, fromcontroller);
	}

	if (mDesc->mSelectedItem != startedAt)
	{
		S_Sound (CHAN_VOICE | CHAN_UI, "menu/cursor", snd_menuvolume, ATTN_NONE);
	}
	return true;
}

//=============================================================================
//
//
//
//=============================================================================

bool DOptionMenu::MouseEvent(int type, int x, int y)
{
	LayoutRows();
	const int line = (y / CleanYfac_1) - mDesc->mDrawTop;

	if (mFocusControl)
	{
		mFocusControl->MouseEvent(type, x, line);
		return true;
	}
	if (mScroll.Mouse(zx::PointerEventOf(type), x, y, mDesc->mScrollPos)) return true;

	const int row = RowAtPixel(y);
	if (row >= 0 && mDesc->mItems[row]->Selectable())
	{
		mDesc->mSelectedItem = row;
		mDesc->mItems[row]->MouseEvent(type, x, line);
		return true;
	}
	y = line;
	mDesc->mSelectedItem = -1;
	return Super::MouseEvent(type, x, y);
}

//=============================================================================
//
//
//
//=============================================================================

void DOptionMenu::Ticker ()
{
	Super::Ticker();
	for(unsigned i=0;i<mDesc->mItems.Size(); i++)
	{
		mDesc->mItems[i]->Ticker();
	}
}

//=============================================================================
//
//
//
//=============================================================================

void DOptionMenu::DrawRow(int row, int y, int indent)
{
	FOptionMenuItem *item = mDesc->mItems[row];
	const bool isSelected = mDesc->mSelectedItem == row;
	const int cur_indent = item->Draw(mDesc, y, RowIndent(item, indent), isSelected);
	// [rc4l] No blinking cursor while the global tab bar holds the arrows: two cursors, one of
	// which is not where the next keypress goes. The selection is kept and drawn again on the
	// way back down.
	if (cur_indent >= 0 && isSelected && item->Selectable() && !zx::GlobalHeader_HasFocus())
	{
		if (((DMenu::MenuTime%8) < 6) || DMenu::CurrentMenu != this)
		{
			M_DrawConText(OptionSettings.mFontColorSelection, cur_indent + 3 * CleanXfac_1, y + OptionSettings.mLinespacing * CleanYfac_1 - 9 * CleanYfac_1, "\xd");
		}
	}
}

//=============================================================================
//
//
//
//=============================================================================

void DOptionMenu::Drawer ()
{
	LayoutRows();
	mScroll.Step(mDesc->mScrollPos);

	if (mDesc->mPosition <= 0 && BigFont && mDesc->mTitle.IsNotEmpty())
	{
		const char *tt = mDesc->mTitle;
		if (*tt == '$') tt = GStrings(tt+1);
		// [rc4l] The title is the one part of an option menu that is NOT positioned from the
		// descriptor, so shifting mPosition for the global tab bar moved every row and left the
		// heading behind, under the bar. Shifted here by the same one number.
		screen->DrawText (BigFont, OptionSettings.mTitleColor,
			(screen->GetWidth() - BigFont->StringWidth(tt) * CleanXfac_1) / 2,
			(10 + zx::GlobalHeader_MenuOffsetY()) * CleanYfac_1,
			tt, DTA_CleanNoMove_1, true, TAG_DONE);
	}

	// [rc4l] UZDoom's rule: values start at the middle, moved right only as far as the labels need, so a mod's wider SMALLFNT no longer pushes them off the screen.
	const int indent = zx::ComputeOptionMenuIndent(mDesc->mIndent, screen->GetWidth(), CleanWidth_1, CleanXfac_1);

	const int fixed = FixedRows();
	for (int i = 0; i < fixed; ++i)
		DrawRow(i, FixedRowTop(i), indent);

	{
		// [rc4l] Two menu pixels more at the top, which the cursor and a heading's strokes use.
		const int top = mScroll.Top() - 2 * CleanYfac_1;
		ScreenClip clip(0, top, screen->GetWidth(), mScroll.Top() + mScroll.rows.view - top);
		for (int i = 0; i < mScroll.rows.Rows(); ++i)
		{
			if (mScroll.RowShown(i)) DrawRow(fixed + i, mScroll.RowY(i), indent);
		}
	}
	mScroll.DrawBar();
	Super::Drawer();
}


//=============================================================================
//
// base class for menu items
//
//=============================================================================

FOptionMenuItem::~FOptionMenuItem()
{
	if (mLabel != NULL) delete [] mLabel;
}

int FOptionMenuItem::Draw(FOptionMenuDescriptor *desc, int y, int indent, bool selected)
{
	return indent;
}

bool FOptionMenuItem::Selectable()
{
	// [TP] Some Zandronum-specific checks..
	if ( IsDisabled() )
		return false;

	return true;
}

bool FOptionMenuItem::MouseEvent(int type, int x, int y)
{
	if (Selectable() && type == DMenu::MOUSE_Release)
	{
		return DMenu::CurrentMenu->MenuEvent(MKEY_Enter, true);
	}
	return false;
}

int  FOptionMenuItem::GetIndent()
{
	return mCentered? 0 : SmallFont->StringWidth(mLabel);
}

void FOptionMenuItem::drawLabel(int indent, int y, EColorRange color, bool grayed)
{
	const char *label = mLabel;
	if (*label == '$') label = GStrings(label+1);

	int overlay = grayed? MAKEARGB(96,48,0,0) : 0;

	int x;
	int w = SmallFont->StringWidth(label) * CleanXfac_1;
	if (!mCentered) x = indent - w;
	else x = (screen->GetWidth() - w) / 2;
	screen->DrawText (SmallFont, color, x, y, label, DTA_CleanNoMove_1, true, DTA_ColorOverlay, overlay, TAG_DONE);
}

// [TP] Is this item not available?
bool FOptionMenuItem::IsDisabled() const
{
	return mDisabled || ( NETWORK_InClientMode() && ( CLIENT_HasRCONAccess() == false ) && IsServerCVar() );
}



void FOptionMenuDescriptor::CalcIndent()
{
	// calculate the menu indent
	int widest = 0, thiswidth;

	for (unsigned i = 0; i < mItems.Size(); i++)
	{
		thiswidth = mItems[i]->GetIndent();
		if (thiswidth > widest) widest = thiswidth;
	}
	mIndent =  widest + 4;
}

//=============================================================================
//
//
//
//=============================================================================

FOptionMenuItem *FOptionMenuDescriptor::GetItem(FName name)
{
	for(unsigned i=0;i<mItems.Size(); i++)
	{
		FName nm = mItems[i]->GetAction(NULL);
		if (nm == name) return mItems[i];
	}
	return NULL;
}




class DGameplayMenu : public DOptionMenu
{
	DECLARE_CLASS(DGameplayMenu, DOptionMenu)

public:
	DGameplayMenu()
	{}

	void Drawer ()
	{
		Super::Drawer();

		// [TP] Added zadmflags, bumped size of 'text' from 64 to 128
		// Note: If all three dmflags are very large, then this text does not fit on smaller
		// resolutions. The text cannot be split in two because then it'll overlap with the title.
		char text[128];
		mysnprintf(text, 128, "dmflags = %d   dmflags2 = %d   zadmflags = %d", *dmflags, *dmflags2, *zadmflags);
		screen->DrawText (SmallFont, OptionSettings.mFontColorValue,
			(screen->GetWidth() - SmallFont->StringWidth (text) * CleanXfac_1) / 2, 0, text,
			DTA_CleanNoMove_1, true, TAG_DONE);
	}
};

IMPLEMENT_CLASS(DGameplayMenu)

class DCompatibilityMenu : public DOptionMenu
{
	DECLARE_CLASS(DCompatibilityMenu, DOptionMenu)

public:
	DCompatibilityMenu()
	{}

	void Drawer ()
	{
		Super::Drawer();

		// [TP] Added zacompatflags, bumped size of 'text' from 64 to 128
		// Note: If all three dmflags are very large, then this text does not fit on smaller
		// resolutions. The text cannot be split in two because then it'll overlap with the title.
		char text[128];
		mysnprintf(text, 128, "compatflags = %d  compatflags2 = %d  zacompatflags = %d", *compatflags, *compatflags2, *zacompatflags);
		screen->DrawText (SmallFont, OptionSettings.mFontColorValue,
			(screen->GetWidth() - SmallFont->StringWidth (text) * CleanXfac_1) / 2, 0, text,
			DTA_CleanNoMove_1, true, TAG_DONE);
	}
};

IMPLEMENT_CLASS(DCompatibilityMenu)

// [Doruk-Aksoy] The items a rebuild replaces are freed by that menu's next one, since the item whose command asked for it is still running.
void M_ReplaceOptionMenuItems (const char *menu, const std::vector<FOptionMenuItem *> &items)
{
	static std::map<std::string, std::vector<FOptionMenuItem *>> retired;

	FMenuDescriptor **desc = MenuDescriptors.CheckKey(FName(menu));
	if (desc == NULL || (*desc)->mType != MDESC_OptionsMenu)
	{
		for (FOptionMenuItem *item : items)
			delete item;
		return;
	}

	std::vector<FOptionMenuItem *> &old = retired[menu];
	for (FOptionMenuItem *item : old)
		delete item;
	old.clear();

	FOptionMenuDescriptor *opt = static_cast<FOptionMenuDescriptor *>(*desc);
	for (unsigned i = 0; i < opt->mItems.Size(); ++i)
		old.push_back(opt->mItems[i]);
	opt->mItems.Clear();
	for (FOptionMenuItem *item : items)
		opt->mItems.Push(item);

	if (opt->mSelectedItem >= static_cast<int>(opt->mItems.Size()))
		opt->mSelectedItem = static_cast<int>(opt->mItems.Size()) - 1;
	opt->CalcIndent();
}
