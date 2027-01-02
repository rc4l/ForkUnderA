/*
** playermenu.cpp
** The player setup menu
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
#include "v_font.h"
#include "gi.h"
#include "gstrings.h"
#include "d_player.h"
#include "d_event.h"
#include "d_gui.h"
#include "c_dispatch.h"
#include "teaminfo.h"
#include "v_palette.h"
#include "r_state.h"
#include "r_data/r_translate.h"
#include "v_text.h"
// [BB] New #includes.
#include "team.h"
#include "menu/playerclass_compute.h"
#include "features/slider-mouse-step/computation/slidermousestep_compute.h"

EXTERN_CVAR (String, playerclass)
EXTERN_CVAR (String, name)
// [BB]
//EXTERN_CVAR (Int, team)
EXTERN_CVAR (Float, autoaim)
// [BB] neverswitchonpickup -> switchonpickup
EXTERN_CVAR(Int, switchonpickup)
EXTERN_CVAR (Bool, cl_run)
// [TP]
EXTERN_CVAR( Int, handicap )

//=============================================================================
//
// Player's name
//
//=============================================================================

FPlayerNameBox::FPlayerNameBox(int x, int y, int height, int frameofs, const char *text, FFont *font, EColorRange color, FName action)
: FListMenuItemSelectable(x, y, height, action), mPlace(SmallFont, CR_WHITE)
{
	mText = copystring(text);
	mFont = font;
	mFontColor = color;
	mFrameSize = frameofs;
	mPlayerName[0] = mEditName[0] = 0;
}

FPlayerNameBox::~FPlayerNameBox()
{
	if (mText != NULL) delete [] mText;
}

//=============================================================================
//
//
//
//=============================================================================

bool FPlayerNameBox::SetString(int i, const char *s)
{
	if (i == 0)
	{
		// [AK] Increased the size to MAXPLAYERNAMEBUFFER.
		strncpy(mPlayerName, s, MAXPLAYERNAMEBUFFER);
		mPlayerName[MAXPLAYERNAMEBUFFER] = 0;
		return true;
	}
	return false;
}

bool FPlayerNameBox::GetString(int i, char *s, int len)
{
	if (i == 0)
	{
		strncpy(s, mPlayerName, len);
		s[len] = 0;
		return true;
	}
	return false;
}

bool FPlayerNameBox::SetValue(int i, int value)
{
	if (i == BOX_RIGHT)
	{
		mRight = value;
		return true;
	}
	return false;
}

//=============================================================================
//
// [rc4l] The search box's look, as wide as the player's picture lets it be.
//
//=============================================================================

void FPlayerNameBox::Drawer(bool selected)
{
	const char *text = mText;
	if (text != NULL)
	{
		if (*text == '$') text = GStrings(text+1);
		screen->DrawText(mFont, selected? OptionSettings.mFontColorSelection : mFontColor, mXpos, mYpos, text, DTA_Clean, true, TAG_DONE);
	}

	// [rc4l] From where DTA_Clean puts it, and to the screen's edge in a menu whose picture is not to the right.
	const int x = mXpos + mFont->StringWidth(text) + 16 + 2 * mFrameSize;
	const int edge = 160 + screen->GetWidth() / 2 / CleanXfac - 2;
	const int right = (mRight > x + 64) ? MIN(mRight, edge) : edge;
	const int width = MAX(right - x, 64) + zx::kMenuBoxSide;
	const int left = screen->GetWidth() / 2 + (x - 160) * CleanXfac;
	const int top = screen->GetHeight() / 2 + (mYpos - 100) * CleanYfac;
	const bool typing = DTextEnterMenu::Editing(mEditName);

	zx::DrawMenuBox(typing ? zx::MenuBoxLook::Typing : zx::MenuBoxLook::Chosen, left - zx::kMenuBoxSide * CleanXfac, top, width * CleanXfac, CleanXfac);
	mSurface = std::make_shared<zx::CleanTextSurface>(left, top, false);
	mPlace = zx::MenuBoxPlace(width);
	mPlace.codes = true;
	if (typing)
	{
		DTextEnterMenu::DrawEntry(mEditName, mSurface, mPlace);
	}
	else
	{
		ScreenClip clip(left, top - CleanYfac, (mPlace.room + 1) * CleanXfac, mPlace.h * CleanYfac);
		screen->DrawText(SmallFont, CR_WHITE, x, mYpos, mPlayerName, DTA_Clean, true, TAG_DONE);
	}
}

//=============================================================================
//
//
//
//=============================================================================

DTextEnterMenu *FPlayerNameBox::Open(bool fromcontroller)
{
	S_Sound (CHAN_VOICE | CHAN_UI, "menu/choose", snd_menuvolume, ATTN_NONE);

	// [rc4l] The codes as they were typed, without the one V_CleanPlayerName ends a coloured name with.
	FString typed = mPlayerName;
	V_UnColorizeString(typed);
	V_RemoveTrailingCrapFromFString(typed);
	mysnprintf(mEditName, countof(mEditName), "%s", typed.GetChars());

	// [TP] Pass allowcolors=true to support colors in player names.
	DTextEnterMenu *input = new DTextEnterMenu(DMenu::CurrentMenu, mEditName, countof(mEditName), 2, fromcontroller, true);
	input->EditInPlace(false);
	M_ActivateMenu(input);
	return input;
}

bool FPlayerNameBox::MenuEvent(int mkey, bool fromcontroller)
{
	if (mkey == MKEY_Enter)
	{
		Open(fromcontroller);
		return true;
	}
	else if (mkey == MKEY_Input)
	{
		SetString(0, mEditName);
		return true;
	}
	return mkey == MKEY_Abort;
}

// [rc4l] A click takes the whole name, and a press may go on to select a part.
bool FPlayerNameBox::MouseEvent(int type, int x, int y)
{
	if (type == DMenu::MOUSE_Click && mSurface != NULL)
	{
		Open(false)->PressAt(mSurface, mPlace, screen->GetWidth() / 2 + (x - 160) * CleanXfac, screen->GetHeight() / 2 + (y - 100) * CleanYfac);
	}
	return true;
}

//=============================================================================
//
// items for the player menu
//
//=============================================================================

FValueTextItem::FValueTextItem(int x, int y, int height, const char *text, FFont *font, EColorRange color, EColorRange valuecolor, FName action, FName values)
: FListMenuItemSelectable(x, y, height, action)
{
	mText = copystring(text);
	mFont = font;
	mFontColor = color;
	mFontColor2 = valuecolor;
	mSelection = 0;
	if (values != NAME_None)
	{
		FOptionValues **opt = OptionValues.CheckKey(values);
		if (opt != NULL) 
		{
			for(unsigned i=0;i<(*opt)->mValues.Size(); i++)
			{
				SetString(i, (*opt)->mValues[i].Text);
			}
		}
	}
}

FValueTextItem::~FValueTextItem()
{
	if (mText != NULL) delete [] mText;
}

//=============================================================================
//
//
//
//=============================================================================

bool FValueTextItem::SetString(int i, const char *s)
{
	// should actually use the index...
	FString str = s;
	if (i==0) mSelections.Clear();
	mSelections.Push(str);
	return true;
}

//=============================================================================
//
//
//
//=============================================================================

bool FValueTextItem::SetValue(int i, int value)
{
	if (i == 0)
	{
		mSelection = value;
		return true;
	}
	return false;
}

bool FValueTextItem::GetValue(int i, int *pvalue)
{
	if (i == 0)
	{
		*pvalue = mSelection;
		return true;
	}
	return false;
}

//=============================================================================
//
//
//
//=============================================================================

bool FValueTextItem::MenuEvent (int mkey, bool fromcontroller)
{
	if (mSelections.Size() > 1)
	{
		if (mkey == MKEY_Left)
		{
			S_Sound (CHAN_VOICE | CHAN_UI, "menu/change", snd_menuvolume, ATTN_NONE);
			if (--mSelection < 0) mSelection = mSelections.Size() - 1;
			return true;
		}
		else if (mkey == MKEY_Right || mkey == MKEY_Enter)
		{
			S_Sound (CHAN_VOICE | CHAN_UI, "menu/change", snd_menuvolume, ATTN_NONE);
			if (++mSelection >= (int)mSelections.Size()) mSelection = 0;
			return true;
		}
	}
	return (mkey == MKEY_Enter);	// needs to eat enter keys so that Activate won't get called
}

//=============================================================================
//
//
//
//=============================================================================

void FValueTextItem::Drawer(bool selected)
{
	const char *text = mText;

	if (*text == '$') text = GStrings(text+1);
	screen->DrawText(mFont, selected? OptionSettings.mFontColorSelection : mFontColor, mXpos, mYpos, text, DTA_Clean, true, TAG_DONE);

	int x = mXpos + mFont->StringWidth(text) + 8;
	if (mSelections.Size() > 0) screen->DrawText(mFont, mFontColor2, x, mYpos, mSelections[mSelection], DTA_Clean, true, TAG_DONE);
}

//=============================================================================
//
// items for the player menu
//
//=============================================================================

// [rc4l] Where a colour slider's number starts from the bar's left, past the twelve cells of a mod's own characters too.
static int NumberX()
{
	return zx::SlidersAreCharacters() ? 12*8 + 4 : zx::kSliderBar + 5;
}

FSliderItem::FSliderItem(int x, int y, int height, const char *text, FFont *font, EColorRange color, FName action, int min, int max, int step)
: FListMenuItemSelectable(x, y, height, action)
{
	mText = copystring(text);
	mFont = font;
	mFontColor = color;
	mSelection = 0;
	mMinrange = min;
	mMaxrange = max;
	mStep = step;
	mTyped[0] = mOpened[0] = 0;
	if (min == 0 && max == 255)
	{
		mShift = (action == NAME_Red) ? 16 : (action == NAME_Green) ? 8 : (action == NAME_Blue) ? 0 : -1;
	}
}

FSliderItem::~FSliderItem()
{
	if (mText != NULL) delete [] mText;
}

//=============================================================================
//
//
//
//=============================================================================

bool FSliderItem::SetValue(int i, int value)
{
	if (i == 0)
	{
		mSelection = value;
		return true;
	}
	if (i == TRACK_COLOR)
	{
		mTrackColor = value;
		return true;
	}
	if (i == TRACK_LIMIT)
	{
		mNumberFits = (BarX() + NumberX() + NumberWidth() + zx::kMenuBoxSide <= value);
		return true;
	}
	return false;
}

bool FSliderItem::GetValue(int i, int *pvalue)
{
	if (i == 0)
	{
		*pvalue = mSelection;
		return true;
	}
	return false;
}

//=============================================================================
//
//
//
//=============================================================================

bool FSliderItem::MenuEvent (int mkey, bool fromcontroller)
{
	if (mShift >= 0 && mkey == MKEY_Enter)
	{
		OpenNumber(fromcontroller);
		return true;
	}
	if (mkey == MKEY_Input || mkey == MKEY_Abort)
	{
		// [rc4l] Anything but a number leaves the slider as it was.
		double typed;
		if (mkey == MKEY_Input && strcmp(mTyped, mOpened) != 0 && zx::ComputeSliderTyped(mTyped, typed))
		{
			mSelection = int(clamp<double>(typed, mMinrange, mMaxrange) + 0.5);
			S_Sound (CHAN_VOICE | CHAN_UI, "menu/change", snd_menuvolume, ATTN_NONE);
		}
		return true;
	}
	if (mkey == MKEY_Left)
	{
		S_Sound (CHAN_VOICE | CHAN_UI, "menu/change", snd_menuvolume, ATTN_NONE);
		if ((mSelection -= mStep) < mMinrange) mSelection = mMinrange;
		return true;
	}
	else if (mkey == MKEY_Right || mkey == MKEY_Enter)
	{
		S_Sound (CHAN_VOICE | CHAN_UI, "menu/change", snd_menuvolume, ATTN_NONE);
		if ((mSelection += mStep) > mMaxrange) mSelection = mMaxrange;
		return true;
	}
	return false;
}

//=============================================================================
//
//
//
//=============================================================================

// [BB] "Green" -> "Handicap"
int FSliderItem::BarX() const
{
	return SmallFont->StringWidth ("Handicap") + 8 + mXpos;
}

// [rc4l] The widest number's, so its box keeps its size.
int FSliderItem::NumberWidth() const
{
	FString widest;
	widest.Format("%d", mMaxrange);
	return SmallFont->StringWidth(widest);
}

// [rc4l] Opens the number for typing, on the screen's letters for a controller.
void FSliderItem::OpenNumber(bool fromcontroller)
{
	S_Sound (CHAN_VOICE | CHAN_UI, "menu/choose", snd_menuvolume, ATTN_NONE);
	mysnprintf(mOpened, countof(mOpened), "%d", mSelection);
	mysnprintf(mTyped, countof(mTyped), "%s", mOpened);
	DTextEnterMenu *input = new DTextEnterMenu(DMenu::CurrentMenu, mTyped, countof(mTyped), 2, fromcontroller);
	input->EditInPlace();
	M_ActivateMenu(input);
}

bool FSliderItem::MouseEvent(int type, int x, int y)
{
	DListMenu *lm = static_cast<DListMenu*>(DMenu::CurrentMenu);
	if (type != DMenu::MOUSE_Click)
	{
		if (!lm->CheckFocus(this)) return false;
	}
	if (type == DMenu::MOUSE_Release)
	{
		lm->ReleaseFocus();

		// [BB] Workaround for the handicap slider.
		if ( mText && strcmp ( mText, "Handicap" ) == 0 )
			handicap = mSelection;
	}

	const bool characters = zx::SlidersAreCharacters();
	int slide_left = BarX();
	int slide_right = slide_left + (characters ? 12*8 : zx::kSliderBar);	// 12 char cells with 8 pixels each.

	// [rc4l] A click on the number opens it.
	const bool overnumber = mShift >= 0 && mNumberFits && x >= slide_left + NumberX() - 3;
	if (type == DMenu::MOUSE_Click && overnumber)
	{
		mNumberPressed = true;
		lm->SetFocus(this);
		return true;
	}
	if (mNumberPressed)
	{
		if (type == DMenu::MOUSE_Release)
		{
			mNumberPressed = false;
			if (overnumber) OpenNumber(false);
		}
		return true;
	}

	if (type == DMenu::MOUSE_Click)
	{
		if (x < slide_left || x >= slide_right) return true;
		mDragFrom = mSelection;
	}

	x = clamp(x, slide_left, slide_right);
	int v = mMinrange + Scale(x - slide_left, mMaxrange - mMinrange, slide_right - slide_left);
	if (!characters)
	{
		const double at = zx::ComputeSliderFractionAt(x - slide_left, zx::kSliderBar, 1, mShift >= 0 ? zx::kColorKnob : zx::kSliderKnob);
		v = mMinrange + int(at * (mMaxrange - mMinrange) + 0.5);
	}
	v = zx::slidermousestep::ComputeSliderMouseValueInt(v, mMinrange, mMaxrange, mMouseStep);	// [rc4l]
	mSelection = v;
	// [rc4l] Once a drag, when it is let go of.
	if (type == DMenu::MOUSE_Release && mSelection != mDragFrom)
	{
		S_Sound (CHAN_VOICE | CHAN_UI, "menu/change", snd_menuvolume, ATTN_NONE);
	}
	if (type == DMenu::MOUSE_Click)
	{
		lm->SetFocus(this);
	}
	return true;
}

//=============================================================================
//
//
//
//=============================================================================

void FSliderItem::DrawSlider (int x, int y, int shown, bool selected)
{
	int range = mMaxrange - mMinrange;
	int cur = shown - mMinrange;

	x = (x - 160) * CleanXfac + screen->GetWidth() / 2;
	y = (y - 100) * CleanYfac + screen->GetHeight() / 2;

	if (!zx::SlidersAreCharacters())
	{
		const double fraction = zx::ComputeSliderFraction(shown, mMinrange, mMaxrange);
		if (mShift >= 0) zx::DrawColorSlider(x, y, zx::kSliderBar, CleanXfac, PalEntry(mTrackColor), mShift, fraction, selected);
		else zx::DrawPictureSlider(x, y, zx::kSliderBar, CleanXfac, fraction, selected);
		return;
	}

	screen->DrawText (ConFont, CR_WHITE, x, y,
		"\x10\x11\x11\x11\x11\x11\x11\x11\x11\x11\x11\x12",
		DTA_CellX, 8 * CleanXfac,
		DTA_CellY, 8 * CleanYfac,
		TAG_DONE);
	screen->DrawText (ConFont, CR_ORANGE, x + (5 + (int)((cur * 78) / range)) * CleanXfac, y,
		"\x13",
		DTA_CellX, 8 * CleanXfac,
		DTA_CellY, 8 * CleanYfac,
		TAG_DONE);
}

//=============================================================================
//
//
//
//=============================================================================

void FSliderItem::Drawer(bool selected)
{
	const char *text = mText;

	if (*text == '$') text = GStrings(text+1);
	screen->DrawText(mFont, selected? OptionSettings.mFontColorSelection : mFontColor, mXpos, mYpos, text, DTA_Clean, true, TAG_DONE);

	const int x = BarX();
	if (mShift < 0)
	{
		DrawSlider (x, mYpos, mSelection, selected);
		return;
	}

	// [rc4l] With no room for a number beside the bar, what is typed stands in the bar's place.
	double shown = mSelection;
	const bool entering = DTextEnterMenu::Editing(mTyped);
	const bool number = !entering || mTyped[0] == 0 || zx::ComputeSliderTyped(mTyped, shown);
	const int left = (x + (mNumberFits ? NumberX() : 3) - 160) * CleanXfac + screen->GetWidth() / 2;
	const int top = (mYpos - 100) * CleanYfac + screen->GetHeight() / 2;
	const int box = NumberWidth() + 2*zx::kMenuBoxSide;
	if (!entering || mNumberFits)
	{
		DrawSlider (x, mYpos, int(clamp<double>(shown, mMinrange, mMaxrange)), selected);
	}
	if (entering)
	{
		DTextEnterMenu::DrawMenuEntry(mTyped, left, top, mNumberFits ? box : zx::kSliderBar,
			number ? zx::MenuBoxLook::Typing : zx::MenuBoxLook::Wrong, false);
	}
	else if (mNumberFits)
	{
		if (selected) zx::DrawMenuBox(zx::MenuBoxLook::Chosen, left - zx::kMenuBoxSide*CleanXfac, top, box * CleanXfac, CleanXfac);
		FString value;
		value.Format("%d", mSelection);
		screen->DrawText(SmallFont, selected ? CR_WHITE : CR_DARKGRAY, x + NumberX(), mYpos, value, DTA_Clean, true, TAG_DONE);
	}
}


//=============================================================================
//
//
//
//=============================================================================

class DPlayerMenu : public DListMenu
{
	DECLARE_CLASS(DPlayerMenu, DListMenu)

	int PlayerClassIndex;
	FPlayerClass *PlayerClass;
	TArray<int> PlayerColorSets;
	TArray<int> PlayerSkins;
	int mRotation;

	void PickPlayerClass ();
	void UpdateColorsets();
	void UpdateSkins();
	void UpdateTranslation();
	void SendNewColor (int red, int green, int blue);

	void PlayerNameChanged(FListMenuItem *li);
	void ColorSetChanged (FListMenuItem *li);
	void ClassChanged (FListMenuItem *li);
	void AutoaimChanged (FListMenuItem *li);
	void SkinChanged (FListMenuItem *li);


public:

	DPlayerMenu() {}
	void Init(DMenu *parent, FListMenuDescriptor *desc);
	bool Responder (event_t *ev);
	bool MenuEvent (int mkey, bool fromcontroller);
	bool MouseEvent(int type, int x, int y);
	void Ticker ();
	void Drawer ();
};

IMPLEMENT_CLASS(DPlayerMenu)

//=============================================================================
//
//
//
//=============================================================================

// [rc4l] Whether the local player may pick a class, the question every class list in this menu asks.
static bool LocalPlayerMayUseClass(int classnum)
{
	return TEAM_IsClassAllowedForPlayer(classnum, &players[consoleplayer]);
}

void DPlayerMenu::Init(DMenu *parent, FListMenuDescriptor *desc)
{
	FListMenuItem *li;

	// [AK] Make sure that upon opening the player setup menu, whatever class
	// the player has selected is allowed. If not, find one that is.
	if (zx::playerclass::ComputeClassNeedsReplacing(players[consoleplayer].userinfo.GetPlayerClassNum(), gameinfo.norandomplayerclass, (int)PlayerClasses.Size(), LocalPlayerMayUseClass))
	{
		const int validClass = players[consoleplayer].userinfo.PlayerClassNumChanged(TEAM_FindValidClassForPlayer(&players[consoleplayer]));
		cvar_set("playerclass", PlayerClasses[validClass].Type->Meta.GetMetaString(APMETA_DisplayName));
	}

	Super::Init(parent, desc);
	PickPlayerClass();
	mRotation = 0;

	li = GetItem(NAME_Playerdisplay);
	if (li != NULL)
	{
		li->SetValue(FListMenuItemPlayerDisplay::PDF_ROTATION, 0);
		li->SetValue(FListMenuItemPlayerDisplay::PDF_MODE, 1);
		li->SetValue(FListMenuItemPlayerDisplay::PDF_TRANSLATE, 1);
		li->SetValue(FListMenuItemPlayerDisplay::PDF_CLASS, players[consoleplayer].userinfo.GetPlayerClassNum());
		if (PlayerClass != NULL && !(GetDefaultByType (PlayerClass->Type)->flags4 & MF4_NOSKIN) &&
			players[consoleplayer].userinfo.GetPlayerClassNum() != -1)
		{
			li->SetValue(FListMenuItemPlayerDisplay::PDF_SKIN, players[consoleplayer].userinfo.GetSkin());
		}
	}

	li = GetItem(NAME_Playerbox);
	if (li != NULL)
	{
		li->SetString(0, name);
	}

	// [TP] Zandronum doesn't support teams in the player setup menu
#if 0
	li = GetItem(NAME_Team);
	if (li != NULL)
	{
		li->SetString(0, "None");
		for(unsigned i=0;i<Teams.Size(); i++)
		{
			li->SetString(i+1, Teams[i].GetName());
		}
		li->SetValue(0, team == TEAM_NONE? 0 : team + 1);
	}
#endif

	int mycolorset = players[consoleplayer].userinfo.GetColorSet();
	int color = players[consoleplayer].userinfo.GetColor();

	UpdateColorsets();

	li = GetItem(NAME_Red);
	if (li != NULL)
	{
		li->Enable(mycolorset == -1);
		li->SetValue(0, RPART(color));
	}

	li = GetItem(NAME_Green);
	if (li != NULL)
	{
		li->Enable(mycolorset == -1);
		li->SetValue(0, GPART(color));
	}

	li = GetItem(NAME_Blue);
	if (li != NULL)
	{
		li->Enable(mycolorset == -1);
		li->SetValue(0, BPART(color));
	}

	li = GetItem(NAME_Class);
	if (li != NULL)
	{
		if (PlayerClasses.Size() == 1)
		{
			li->SetString(0, GetPrintableDisplayName(PlayerClasses[0].Type));
			li->SetValue(0, 0);
		}
		else
		{
			// [XA] Remove the "Random" option if the relevant gameinfo flag is set.
			if(!gameinfo.norandomplayerclass)
				li->SetString(0, "Random");
			// [rc4l] Ported from zandronum@469e5f569641f993f402e2604bfcf37b236179aa: only the classes the local player may use are listed.
			int row = gameinfo.norandomplayerclass ? 0 : 1;
			for(unsigned i=0; i< PlayerClasses.Size(); i++)
			{
				if (!LocalPlayerMayUseClass(i))
					continue;
				li->SetString(row++, GetPrintableDisplayName(PlayerClasses[i].Type));
			}
			li->SetValue(0, zx::playerclass::ComputeMenuRowOfClass(players[consoleplayer].userinfo.GetPlayerClassNum(), gameinfo.norandomplayerclass, (int)PlayerClasses.Size(), LocalPlayerMayUseClass));
		}
	}

	UpdateSkins();

	li = GetItem(NAME_Gender);
	if (li != NULL)
	{
		li->SetValue(0, players[consoleplayer].userinfo.GetGender());
	}

	li = GetItem(NAME_Autoaim);
	if (li != NULL)
	{
		int sel = 
			autoaim == 0 ? 0 :
			autoaim <= 0.25 ? 1 :
			autoaim <= 0.5 ? 2 :
			autoaim <= 1 ? 3 :
			autoaim <= 2 ? 4 :
			autoaim <= 3 ? 5:6;
		li->SetValue(0, sel);
	}

	li = GetItem(NAME_Switch);
	if (li != NULL)
	{
		// [BB] neverswitchonpickup -> switchonpickup
		li->SetValue(0, switchonpickup);
	}

	li = GetItem(NAME_AlwaysRun);
	if (li != NULL)
	{
		li->SetValue(0, cl_run);
	}

	// [TP]
	li = GetItem( NAME_Handicap );
	if ( li != NULL )
	{
		li->SetValue( 0, handicap );
	}

	if (mDesc->mSelectedItem < 0) mDesc->mSelectedItem = 1;

}

//=============================================================================
//
//
//
//=============================================================================

bool DPlayerMenu::Responder (event_t *ev)
{
	if (ev->type == EV_GUI_Event && ev->subtype == EV_GUI_Char && ev->data1 == ' ')
	{
		// turn the player sprite around
		mRotation = 8 - mRotation;
		FListMenuItem *li = GetItem(NAME_Playerdisplay);
		if (li != NULL)
		{
			li->SetValue(FListMenuItemPlayerDisplay::PDF_ROTATION, mRotation);
		}
		return true;
	}
	return Super::Responder(ev);
}

//=============================================================================
//
//
//
//=============================================================================

void DPlayerMenu::UpdateTranslation()
{
	int PlayerColor = players[consoleplayer].userinfo.GetColor();
	int	PlayerSkin = players[consoleplayer].userinfo.GetSkin();
	int PlayerColorset = players[consoleplayer].userinfo.GetColorSet();

	if (PlayerClass != NULL)
	{
		PlayerSkin = R_FindSkin (skins[PlayerSkin].name, int(PlayerClass - &PlayerClasses[0]));
		R_GetPlayerTranslation(PlayerColor,
			P_GetPlayerColorSet(PlayerClass->Type->TypeName, PlayerColorset),
			&skins[PlayerSkin], translationtables[TRANSLATION_Players][MAXPLAYERS]);
	}
}

//=============================================================================
//
//
//
//=============================================================================

void DPlayerMenu::PickPlayerClass()
{

	/*
	// What's the point of this? Aren't we supposed to edit the
	// userinfo?
	if (players[consoleplayer].mo != NULL)
	{
		PlayerClassIndex = players[consoleplayer].CurrentPlayerClass;
	}
	else
	*/
	{
		int pclass = 0;
		// [GRB] Pick a class from player class list
		if (PlayerClasses.Size () > 1)
		{
			pclass = players[consoleplayer].userinfo.GetPlayerClassNum();

			if (pclass < 0)
			{
				pclass = (MenuTime>>7) % PlayerClasses.Size ();
			}
		}
		PlayerClassIndex = pclass;
	}
	PlayerClass = &PlayerClasses[PlayerClassIndex];
	UpdateTranslation();
}

//=============================================================================
//
//
//
//=============================================================================

void DPlayerMenu::SendNewColor (int red, int green, int blue)
{
	char command[24];

	players[consoleplayer].userinfo.ColorChanged(MAKERGB(red,green,blue));
	mysnprintf (command, countof(command), "color \"%02x %02x %02x\"", red, green, blue);
	C_DoCommand (command);
	UpdateTranslation();
}

//=============================================================================
//
//
//
//=============================================================================

void DPlayerMenu::UpdateColorsets()
{
	FListMenuItem *li = GetItem(NAME_Color);
	if (li != NULL)
	{
		int sel = 0;
		P_EnumPlayerColorSets(PlayerClass->Type->TypeName, &PlayerColorSets);
		li->SetString(0, "Custom");
		for(unsigned i=0;i<PlayerColorSets.Size(); i++)
		{
			FPlayerColorSet *colorset = P_GetPlayerColorSet(PlayerClass->Type->TypeName, PlayerColorSets[i]);
			li->SetString(i+1, colorset->Name);
		}
		int mycolorset = players[consoleplayer].userinfo.GetColorSet();
		if (mycolorset != -1)
		{
			for(unsigned i=0;i<PlayerColorSets.Size(); i++)
			{
				if (PlayerColorSets[i] == mycolorset)
				{
					sel = i+1;
				}
			}
		}
		li->SetValue(0, sel);
	}
}

//=============================================================================
//
//
//
//=============================================================================

void DPlayerMenu::UpdateSkins()
{
	int sel = 0;
	int skin;
	FListMenuItem *li = GetItem(NAME_Skin);
	if (li != NULL)
	{
		if (GetDefaultByType (PlayerClass->Type)->flags4 & MF4_NOSKIN ||
			players[consoleplayer].userinfo.GetPlayerClassNum() == -1)
		{
			li->SetString(0, "Base");
			li->SetValue(0, 0);
			skin = 0;
		}
		else
		{
			PlayerSkins.Clear();
			// [BB] numskins -> skins.Size()
			for(int i=0;i<(int)skins.Size(); i++)
			{
				if (PlayerClass->CheckSkin(i))
				{
					// [BB] Support for hidden skins.
					if ( skins[i].bRevealed == false )
						continue;

					int j = PlayerSkins.Push(i);
					li->SetString(j, skins[i].name);
					if (players[consoleplayer].userinfo.GetSkin() == i)
					{
						sel = j;
					}
				}
			}
			li->SetValue(0, sel);
			skin = PlayerSkins[sel];
		}
		li = GetItem(NAME_Playerdisplay);
		if (li != NULL)
		{
			li->SetValue(FListMenuItemPlayerDisplay::PDF_SKIN, skin);
		}
	}
	UpdateTranslation();
}

//=============================================================================
//
//
//
//=============================================================================

void DPlayerMenu::PlayerNameChanged(FListMenuItem *li)
{
	// [AK] Increased the size to MAXPLAYERNAMEBUFFER.
	char pp[MAXPLAYERNAMEBUFFER+1];
	const char *p;
	if (li->GetString(0, pp, MAXPLAYERNAMEBUFFER))
	{
		FString command("name \"");

		// Escape any backslashes or quotation marks before sending the name to the console.
		for (p = pp; *p != '\0'; ++p)
		{
			if (*p == '"' || *p == '\\')
			{
				command << '\\';
			}
			command << *p;
		}
		command << '"';
		C_DoCommand (command);
		li->SetString(0, name);	// [rc4l] As V_CleanPlayerName left it.
	}
}

//=============================================================================
//
//
//
//=============================================================================

void DPlayerMenu::ColorSetChanged (FListMenuItem *li)
{
	int	sel;

	if (li->GetValue(0, &sel))
	{
		int mycolorset = -1;

		if (sel > 0) mycolorset = PlayerColorSets[sel-1];

		FListMenuItem *red   = GetItem(NAME_Red);
		FListMenuItem *green = GetItem(NAME_Green);
		FListMenuItem *blue  = GetItem(NAME_Blue);

		// disable the sliders if a valid colorset is selected
		if (red != NULL) red->Enable(mycolorset == -1);
		if (green != NULL) green->Enable(mycolorset == -1);
		if (blue != NULL) blue->Enable(mycolorset == -1);

		char command[24];
		players[consoleplayer].userinfo.ColorSetChanged(mycolorset);
		mysnprintf(command, countof(command), "colorset %d", mycolorset);
		C_DoCommand(command);
		UpdateTranslation();
	}
}

//=============================================================================
//
//
//
//=============================================================================

void DPlayerMenu::ClassChanged (FListMenuItem *li)
{
	if (PlayerClasses.Size () == 1)
	{
		return;
	}

	int	sel;

	if (li->GetValue(0, &sel))
	{
		// [rc4l] A row counts only the allowed classes, and one past them changes nothing.
		const int pick = zx::playerclass::ComputeClassOfMenuRow(sel, gameinfo.norandomplayerclass, (int)PlayerClasses.Size(), LocalPlayerMayUseClass);
		if (pick != zx::playerclass::NO_CLASS)
			players[consoleplayer].userinfo.PlayerClassNumChanged(pick);
		PickPlayerClass();

		cvar_set ("playerclass", sel == 0 && !gameinfo.norandomplayerclass ? "Random" : PlayerClass->Type->Meta.GetMetaString (APMETA_DisplayName));

		UpdateSkins();
		UpdateColorsets();
		UpdateTranslation();

		li = GetItem(NAME_Playerdisplay);
		if (li != NULL)
		{
			li->SetValue(FListMenuItemPlayerDisplay::PDF_CLASS, players[consoleplayer].userinfo.GetPlayerClassNum());
		}
	}
}

//=============================================================================
//
//
//
//=============================================================================

void DPlayerMenu::SkinChanged (FListMenuItem *li)
{
	if (GetDefaultByType (PlayerClass->Type)->flags4 & MF4_NOSKIN ||
		players[consoleplayer].userinfo.GetPlayerClassNum() == -1)
	{
		return;
	}

	int	sel;

	if (li->GetValue(0, &sel))
	{
		sel = PlayerSkins[sel];
		players[consoleplayer].userinfo.SkinNumChanged(sel);
		UpdateTranslation();
		cvar_set ("skin", skins[sel].name);

		li = GetItem(NAME_Playerdisplay);
		if (li != NULL)
		{
			li->SetValue(FListMenuItemPlayerDisplay::PDF_SKIN, sel);
		}
	}
}

//=============================================================================
//
//
//
//=============================================================================

void DPlayerMenu::AutoaimChanged (FListMenuItem *li)
{
	static const float ranges[] = { 0, 0.25, 0.5, 1, 2, 3, 5000 };

	int	sel;

	if (li->GetValue(0, &sel))
	{
		autoaim = ranges[sel];
	}
}

//=============================================================================
//
//
//
//=============================================================================

bool DPlayerMenu::MenuEvent (int mkey, bool fromcontroller)
{
	int v;
	if (mDesc->mSelectedItem >= 0)
	{
		FListMenuItem *li = mDesc->mItems[mDesc->mSelectedItem];
		if (li->MenuEvent(mkey, fromcontroller))
		{
			FName current = li->GetAction(NULL);
			switch(current)
			{
				// item specific handling comes here

			case NAME_Playerbox:
				if (mkey == MKEY_Input)
				{
					PlayerNameChanged(li);
				}
				break;

			case NAME_Team:
				if (li->GetValue(0, &v))
				{
					// [BB] TEAM_NONE -> MAX_TEAMS
					// [BB] FIXME
					//team = v==0? MAX_TEAMS : v-1;
				}
				break;

			case NAME_Color:
					ColorSetChanged(li);
					break;

			case NAME_Red:
				if (li->GetValue(0, &v))
				{
					uint32 color = players[consoleplayer].userinfo.GetColor();
					SendNewColor (v, GPART(color), BPART(color));
				}
				break;

			case NAME_Green:
				if (li->GetValue(0, &v))
				{
					uint32 color = players[consoleplayer].userinfo.GetColor();
					SendNewColor (RPART(color), v, BPART(color));
				}
				break;

			case NAME_Blue:
				if (li->GetValue(0, &v))
				{
					uint32 color = players[consoleplayer].userinfo.GetColor();
					SendNewColor (RPART(color), GPART(color), v);
				}
				break;

			case NAME_Class:
				ClassChanged(li);
				break;

			case NAME_Skin:
				SkinChanged(li);
				break;

			case NAME_Gender:
				if (li->GetValue(0, &v))
				{
					cvar_set ("gender", v==0? "male" : v==1? "female" : "other");
				}
				break;

			case NAME_Autoaim:
				AutoaimChanged(li);
				break;

			case NAME_Switch:
				if (li->GetValue(0, &v))
				{
					// [BB] neverswitchonpickup -> switchonpickup
					switchonpickup = !!v;
				}
				break;

			case NAME_AlwaysRun:
				if (li->GetValue(0, &v))
				{
					cl_run = !!v;
				}
				break;

			case NAME_Handicap:
				if ( li->GetValue( 0, &v ))
				{
					handicap = v;
				}

			default:
				break;
			}
			return true;
		}
	}
	return Super::MenuEvent(mkey, fromcontroller);
}


bool DPlayerMenu::MouseEvent(int type, int x, int y)
{
	int v;
	FListMenuItem *li = mFocusControl;
	bool res = Super::MouseEvent(type, x, y);
	if (li == NULL) li = mFocusControl;
	if (li != NULL)
	{
		// Check if the colors have changed
		FName current = li->GetAction(NULL);
		switch(current)
		{
		case NAME_Red:
			if (li->GetValue(0, &v))
			{
				uint32 color = players[consoleplayer].userinfo.GetColor();
				SendNewColor (v, GPART(color), BPART(color));
			}
			break;

		case NAME_Green:
			if (li->GetValue(0, &v))
			{
				uint32 color = players[consoleplayer].userinfo.GetColor();
				SendNewColor (RPART(color), v, BPART(color));
			}
			break;

		case NAME_Blue:
			if (li->GetValue(0, &v))
			{
				uint32 color = players[consoleplayer].userinfo.GetColor();
				SendNewColor (RPART(color), GPART(color), v);
			}
			break;
		}
	}
	return res;
}

//=============================================================================
//
//
//
//=============================================================================

void DPlayerMenu::Ticker ()
{

	Super::Ticker();
}

//=============================================================================
//
//
//
//=============================================================================

void DPlayerMenu::Drawer ()
{
	// [rc4l] Each colour slider's bar is drawn from all three, and its number keeps clear of the player's picture.
	static const ENamedName parts[] = { NAME_Red, NAME_Green, NAME_Blue };
	int color[3] = { 0, 0, 0 };
	for (int i = 0; i < 3; i++)
	{
		FListMenuItem *li = GetItem(parts[i]);
		if (li != NULL) li->GetValue(0, &color[i]);
	}
	FListMenuItem *display = GetItem(NAME_Playerdisplay);
	FListMenuItem *namebox = GetItem(NAME_Playerbox);
	if (namebox != NULL && display != NULL) namebox->SetValue(FPlayerNameBox::BOX_RIGHT, display->GetX() + 72);
	for (int i = 0; i < 3; i++)
	{
		FListMenuItem *li = GetItem(parts[i]);
		if (li == NULL) continue;
		li->SetValue(FSliderItem::TRACK_COLOR, MAKERGB(color[0], color[1], color[2]));
		li->SetValue(FSliderItem::TRACK_LIMIT, display != NULL ? display->GetX() : 320);
	}

	Super::Drawer();

	// [rc4l] Under the middle of the player's picture, as far as the screen's edge lets it.
	const int middle = display != NULL ? display->GetX() + 36 : 320 - 32 - 32;
	const int edge = 160 + screen->GetWidth() / 2 / CleanXfac;
	const char *str = "PRESS " TEXTCOLOR_WHITE "SPACE";
	screen->DrawText (SmallFont, CR_GOLD, MIN(middle - SmallFont->StringWidth (str)/2, edge - SmallFont->StringWidth (str)),
		50 + 48 + 70, str,
		DTA_Clean, true, TAG_DONE);
	str = mRotation ? "TO SEE FRONT" : "TO SEE BACK";
	screen->DrawText (SmallFont, CR_GOLD, MIN(middle - SmallFont->StringWidth (str)/2, edge - SmallFont->StringWidth (str)),
		50 + 48 + 70 + SmallFont->GetHeight (), str,
		DTA_Clean, true, TAG_DONE);

}
