/*
** optionmenuitems.h
** Control items for option menus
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

#include <cfloat>
#include "menu/restartnote_compute.h"
#include "features/slider-mouse-step/computation/slidermousestep_compute.h"

void M_DrawConText (int color, int x, int y, const char *str);
void M_SetVideoMode();



//=============================================================================
//
// opens a submenu, action is a submenu name
//
//=============================================================================

class FOptionMenuItemSubmenu : public FOptionMenuItem
{
	int mParam;
public:
	FOptionMenuItemSubmenu(const char *label, const char *menu, int param = 0)
		: FOptionMenuItem(label, menu)
	{
		mParam = param;
	}

	int Draw(FOptionMenuDescriptor *desc, int y, int indent, bool selected)
	{
		drawLabel(indent, y, selected? OptionSettings.mFontColorSelection : OptionSettings.mFontColorMore);
		return indent;
	}

	bool Activate()
	{
		S_Sound (CHAN_VOICE | CHAN_UI, "menu/choose", snd_menuvolume, ATTN_NONE);
		M_SetMenu(mAction, mParam);
		return true;
	}
};


//=============================================================================
//
// Executes a CCMD, action is a CCMD name
//
//=============================================================================

class FOptionMenuItemCommand : public FOptionMenuItemSubmenu
{
	bool mUnsafe;
public:
	// [rc4l] Unsafe unless menudef trusts it (features/command-safety's ComputeMenuCommandUnsafe).
	FOptionMenuItemCommand(const char *label, const char *menu, bool unsafe = true)
		: FOptionMenuItemSubmenu(label, menu)
	{
		mUnsafe = unsafe;
	}

	// [BB] Moved implementation to c_dispatch.cpp
	bool Activate();

};

//=============================================================================
//
// Executes a CCMD after confirmation, action is a CCMD name
//
//=============================================================================

class FOptionMenuItemSafeCommand : public FOptionMenuItemCommand
{
	// action is a CCMD
public:
	FOptionMenuItemSafeCommand(const char *label, const char *menu, bool unsafe)
		: FOptionMenuItemCommand(label, menu, unsafe)
	{
	}

	bool MenuEvent (int mkey, bool fromcontroller)
	{
		// [rc4l] A confirmed command runs as the item's own, so a mod's menu cannot reach an unsafe command by asking first.
		if (mkey == MKEY_MBYes)
		{
			return FOptionMenuItemCommand::Activate();
		}
		return FOptionMenuItemCommand::MenuEvent(mkey, fromcontroller);
	}

	bool Activate()
	{
		M_StartMessage("Do you really want to do this?", 0);
		return true;
	}
};

//=============================================================================
//
// Base class for option lists
//
//=============================================================================

class FOptionMenuItemOptionBase : public FOptionMenuItem
{
protected:
	// action is a CVAR
	FName mValues;	// Entry in OptionValues table
	FBaseCVar *mGrayCheck;
	int mCenter;
public:

	enum
	{
		OP_VALUES = 0x11001
	};

	FOptionMenuItemOptionBase(const char *label, const char *menu, const char *values, const char *graycheck, int center)
		: FOptionMenuItem(label, menu)
	{
		mValues = values;
		mGrayCheck = (FBoolCVar*)FindCVar(graycheck, NULL);
		mCenter = center;
	}

	bool SetString(int i, const char *newtext)
	{
		if (i == OP_VALUES) 
		{
			FOptionValues **opt = OptionValues.CheckKey(newtext);
			mValues = newtext;
			if (opt != NULL && *opt != NULL) 
			{
				int s = GetSelection();
				if (s >= (int)(*opt)->mValues.Size()) s = 0;
				SetSelection(s);	// readjust the CVAR if its value is outside the range now
				return true;
			}
		}
		return false;
	}



	//=============================================================================
	virtual int GetSelection() = 0;
	virtual void SetSelection(int Selection) = 0;

	//=============================================================================
	bool IsGrayed()
	{
		// [TP] Also gray it if we cannot edit this cvar for some other reason.
		return (mGrayCheck != NULL && !(mGrayCheck->GetGenericRep(CVAR_Bool).Bool)) || IsDisabled();
	}

	// [rc4l] The text the row shows for its current value, which Draw and a note beside it both measure.
	const char *ValueText()
	{
		int Selection = GetSelection();
		FOptionValues **opt = OptionValues.CheckKey(mValues);
		if (Selection < 0 || opt == NULL || *opt == NULL)
		{
			return "Unknown";
		}
		return (*opt)->mValues[Selection].Text;
	}

	//=============================================================================
	int Draw(FOptionMenuDescriptor *desc, int y, int indent, bool selected)
	{
		bool grayed = IsGrayed();

		if (mCenter)
		{
			indent = (screen->GetWidth() / 2);
		}
		drawLabel(indent, y, selected? OptionSettings.mFontColorSelection : OptionSettings.mFontColor, grayed);

		int overlay = grayed? MAKEARGB(96,48,0,0) : 0;
		screen->DrawText (SmallFont, OptionSettings.mFontColorValue, indent + CURSORSPACE, y,
			ValueText(), DTA_CleanNoMove_1, true, DTA_ColorOverlay, overlay, TAG_DONE);
		return indent;
	}

	//=============================================================================
	bool MenuEvent (int mkey, bool fromcontroller)
	{
		FOptionValues **opt = OptionValues.CheckKey(mValues);
		if (opt != NULL && *opt != NULL && (*opt)->mValues.Size() > 0)
		{
			int Selection = GetSelection();
			if (mkey == MKEY_Left)
			{
				if (Selection == -1) Selection = 0;
				else if (--Selection < 0) Selection = (*opt)->mValues.Size()-1;
			}
			else if (mkey == MKEY_Right || mkey == MKEY_Enter)
			{
				if (++Selection >= (int)(*opt)->mValues.Size()) Selection = 0;
			}
			else
			{
				return FOptionMenuItem::MenuEvent(mkey, fromcontroller);
			}
			SetSelection(Selection);
			S_Sound (CHAN_VOICE | CHAN_UI, "menu/change", snd_menuvolume, ATTN_NONE);
		}
		return true;
	}

	bool Selectable()
	{
		// [TP] We also need to check the base class's Selectable
		return !(mGrayCheck != NULL && !(mGrayCheck->GetGenericRep(CVAR_Bool).Bool))
			&& FOptionMenuItem::Selectable();
	}
};

//=============================================================================
//
// Change a CVAR, action is the CVAR name
//
//=============================================================================

class FOptionMenuItemOption : public FOptionMenuItemOptionBase
{
protected:
	// action is a CVAR
	FBaseCVar *mCVar;
public:

	FOptionMenuItemOption(const char *label, const char *menu, const char *values, const char *graycheck, int center)
		: FOptionMenuItemOptionBase(label, menu, values, graycheck, center)
	{
		mCVar = FindCVar(mAction, NULL);
	}

	// [TP] Can the give item be selected?
	virtual bool IsOptionSelectable ( double )
	{
		return true;
	}

	//=============================================================================
	int GetSelection()
	{
		int Selection = -1;
		FOptionValues **opt = OptionValues.CheckKey(mValues);
		if (opt != NULL && *opt != NULL && mCVar != NULL && (*opt)->mValues.Size() > 0)
		{
			if ((*opt)->mValues[0].TextValue.IsEmpty())
			{
				UCVarValue cv = mCVar->GetGenericRep(CVAR_Float);
				for(unsigned i = 0; i < (*opt)->mValues.Size(); i++)
				{ 
					// [TP]
					if ( IsOptionSelectable(( *opt )->mValues[i].Value ) == false )
						continue;

					if (fabs(cv.Float - (*opt)->mValues[i].Value) < FLT_EPSILON)
					{
						Selection = i;
						break;
					}
				}
			}
			else
			{
				UCVarValue cv = mCVar->GetGenericRep(CVAR_String);
				for(unsigned i = 0; i < (*opt)->mValues.Size(); i++)
				{
					if ((*opt)->mValues[i].TextValue.CompareNoCase(cv.String) == 0)
					{
						Selection = i;
						break;
					}
				}
			}
		}
		return Selection;
	}

	void SetSelection(int Selection)
	{
		UCVarValue value;
		FOptionValues **opt = OptionValues.CheckKey(mValues);
		if (opt != NULL && *opt != NULL && mCVar != NULL && (*opt)->mValues.Size() > 0)
		{
			if ((*opt)->mValues[0].TextValue.IsEmpty())
			{
				value.Float = (float)(*opt)->mValues[Selection].Value;
				mCVar->SetGenericRep (value, CVAR_Float);
			}
			else
			{
				value.String = (*opt)->mValues[Selection].TextValue.LockBuffer();
				mCVar->SetGenericRep (value, CVAR_String);
				(*opt)->mValues[Selection].TextValue.UnlockBuffer();
			}
		}
	}

	// [TP]
	bool IsServerCVar() const override
	{
		return mCVar && mCVar->IsServerCVar();
	}
};

//=============================================================================
//
// [rc4l] An option that takes effect only after a restart: once its cvar differs from launchcvar, which holds the value the game started with in the same type, a white note beside the value says so.
//
//=============================================================================

class FOptionMenuItemRestartOption : public FOptionMenuItemOption
{
	FBaseCVar *mLaunchCVar;
public:

	FOptionMenuItemRestartOption(const char *label, const char *menu, const char *values, const char *launchcvar, const char *graycheck, int center)
		: FOptionMenuItemOption(label, menu, values, graycheck, center)
	{
		mLaunchCVar = FindCVar(launchcvar, NULL);
	}

	int Draw(FOptionMenuDescriptor *desc, int y, int indent, bool selected)
	{
		indent = FOptionMenuItemOption::Draw(desc, y, indent, selected);
		if (mCVar == NULL || mLaunchCVar == NULL) return indent;
		static const char *const wordings[] = { "(restart the game to apply)", "(restart to apply)", "(restart)" };
		const int count = (int)(sizeof(wordings) / sizeof(wordings[0]));
		int widths[count];
		for (int i = 0; i < count; ++i) widths[i] = SmallFont->StringWidth(wordings[i]);
		// [rc4l] The note starts a space after the value at its own scale, and stops one clean pixel short of the edge for the rounding below.
		const int valueRight = indent + CURSORSPACE + SmallFont->StringWidth(ValueText()) * CleanXfac_1;
		const int gap = SmallFont->StringWidth(" ");
		const FString value = mCVar->GetGenericRep(CVAR_String).String;
		const FString launched = mLaunchCVar->GetGenericRep(CVAR_String).String;
		const zx::RestartNoteFit fit = zx::ComputeRestartNote(value, launched, !(mLaunchCVar->GetFlags() & CVAR_ISDEFAULT), IsGrayed(),
			valueRight, gap, screen->GetWidth() - CleanXfac_1, CleanXfac_1, widths, count);
		if (fit.wording < 0) return indent;
		// [rc4l] A note smaller than the menu's text is drawn on a virtual screen that many times smaller, centred on the row, and kept to its ratio so a widescreen does not squeeze it toward the middle.
		const int s = fit.scale;
		const int left = valueRight + gap * s;
		const int top = y + SmallFont->GetHeight() * (CleanYfac_1 - s) / 2;
		screen->DrawText(SmallFont, CR_WHITE, (left + s - 1) / s, top / s, wordings[fit.wording],
			DTA_VirtualWidth, screen->GetWidth() / s, DTA_VirtualHeight, screen->GetHeight() / s, DTA_KeepRatio, true, TAG_DONE);
		return indent;
	}
};

// [rc4l] DEnterKey moved to menu.h (declaration) + menu.cpp (bodies) so freeform menus can see it.

//=============================================================================
//
// // Edit a key binding, Action is the CCMD to bind
//
//=============================================================================

class FOptionMenuItemControl : public FOptionMenuItem
{
	FKeyBindings *mBindings;
	int mInput;
	bool mWaiting;
public:

	FOptionMenuItemControl(const char *label, const char *menu, FKeyBindings *bindings)
		: FOptionMenuItem(label, menu)
	{
		mBindings = bindings;
		mWaiting = false;
	}


	//=============================================================================
	int Draw(FOptionMenuDescriptor *desc, int y, int indent, bool selected)
	{
		drawLabel(indent, y, mWaiting? OptionSettings.mFontColorHighlight: 
			(selected? OptionSettings.mFontColorSelection : OptionSettings.mFontColor));

		char description[64];
		int Key1, Key2;

		mBindings->GetKeysForCommand(mAction, &Key1, &Key2);
		C_NameKeys (description, Key1, Key2);
		if (description[0])
		{
			M_DrawConText(CR_WHITE, indent + CURSORSPACE, y + (OptionSettings.mLinespacing-8)*CleanYfac_1, description);
		}
		else
		{
			screen->DrawText(SmallFont, CR_BLACK, indent + CURSORSPACE, y + (OptionSettings.mLinespacing-8)*CleanYfac_1, "---",
				DTA_CleanNoMove_1, true, TAG_DONE);
		}
		return indent;
	}

	//=============================================================================
	bool MenuEvent(int mkey, bool fromcontroller)
	{
		if (mkey == MKEY_Input)
		{
			mWaiting = false;
			mBindings->SetBind(mInput, mAction);
			return true;
		}
		else if (mkey == MKEY_Clear)
		{
			mBindings->UnbindACommand(mAction);
			return true;
		}
		else if (mkey == MKEY_Abort)
		{
			mWaiting = false;
			return true;
		}
		return false;
	}

	bool Activate()
	{
		S_Sound (CHAN_VOICE | CHAN_UI, "menu/choose", snd_menuvolume, ATTN_NONE);
		mWaiting = true;
		DMenu *input = new DEnterKey(DMenu::CurrentMenu, &mInput);
		M_ActivateMenu(input);
		return true;
	}
};

//=============================================================================
//
//
//
//=============================================================================

class FOptionMenuItemStaticText : public FOptionMenuItem
{
	EColorRange mColor;
public:
	FOptionMenuItemStaticText(const char *label, bool header)
		: FOptionMenuItem(label, NAME_None, true)
	{
		mColor = header? OptionSettings.mFontColorHeader : OptionSettings.mFontColor;
	}

	// [rc4l] Explicit font colour, for the GZDoom `StaticText "text", <colorname>` form.
	FOptionMenuItemStaticText(const char *label, EColorRange color)
		: FOptionMenuItem(label, NAME_None, true)
	{
		mColor = color;
	}

	int Draw(FOptionMenuDescriptor *desc, int y, int indent, bool selected)
	{
		drawLabel(indent, y, mColor);
		return -1;
	}

	bool Selectable()
	{
		return false;
	}

};

//=============================================================================
//
//
//
//=============================================================================

class FOptionMenuItemStaticTextSwitchable : public FOptionMenuItem
{
	EColorRange mColor;
	FString mAltText;
	int mCurrent;

public:
	FOptionMenuItemStaticTextSwitchable(const char *label, const char *label2, FName action, bool header)
		: FOptionMenuItem(label, action, true)
	{
		mColor = header? OptionSettings.mFontColorHeader : OptionSettings.mFontColor;
		mAltText = label2;
		mCurrent = 0;
	}

	int Draw(FOptionMenuDescriptor *desc, int y, int indent, bool selected)
	{
		const char *txt = mCurrent? (const char*)mAltText : mLabel;
		int w = SmallFont->StringWidth(txt) * CleanXfac_1;
		int x = (screen->GetWidth() - w) / 2;
		screen->DrawText (SmallFont, mColor, x, y, txt, DTA_CleanNoMove_1, true, TAG_DONE);
		return -1;
	}

	bool SetValue(int i, int val)
	{
		if (i == 0) 
		{
			mCurrent = val;
			return true;
		}
		return false;
	}

	bool SetString(int i, const char *newtext)
	{
		if (i == 0) 
		{
			mAltText = newtext;
			return true;
		}
		return false;
	}

	bool Selectable()
	{
		return false;
	}
};

//=============================================================================
//
//
//
//=============================================================================

class FOptionMenuSliderBase : public FOptionMenuItem
{
	// action is a CVAR
	double mMin, mMax, mStep;
	double mMouseStep = 0;	// [rc4l] fua_MouseStep, 0 to drag freely
	int mShowValue;
	int mDrawX;
	zx::SliderPlace mPlace;		// [rc4l] as last drawn

	// [rc4l] The number being typed, and as it opened, which closes without writing it back.
	bool mNumberPressed = false;
	char mTyped[24];
	char mOpened[24];

	// [rc4l] PROVENANCE: NO UPSTREAM COMMIT -- ours.
	//   SUPERSEDED BY: nothing. Upstream's slider (optionmenuitems.zs, OptionMenuSliderBase::
	//   MouseEvent) writes the CVAR on every drag event exactly as ours did, so there is no fix
	//   there to take and no reason to expect one.
	//   ON PORT: keep this. It is behaviour upstream does not have.
	//
	// A dragged slider whose CVAR resizes the display moves the ground under the drag: the render
	// target changes size mid-gesture, the pointer maps to a different place in it, and the thumb
	// slides away from the cursor. Holding the value until the button comes up leaves one
	// coordinate space for the whole drag.
	bool mDeferApply;
	bool mDragging;
	double mPendingValue;
	double mDragFrom = 0;

public:
	// [TP] Now takes menu as well
	FOptionMenuSliderBase(const char *label, double min, double max, double step, int showval, FName menu = NAME_None, bool deferApply = false)
		: FOptionMenuItem(label, menu)
	{
		mMin = min;
		mMax = max;
		mStep = step;
		mShowValue = showval;
		mDrawX = 0;
		mDeferApply = deferApply;
		mDragging = false;
		mPendingValue = 0;
	}

	virtual double GetSliderValue() = 0;
	virtual void SetSliderValue(double val) = 0;

	// [rc4l] The bar on its own, and how far along it the pointer is.
	virtual void DrawBar(int x, int y, int length, double fraction, bool selected)
	{
		zx::DrawMenuSlider(x, y + (OptionSettings.mLinespacing-8)*CleanYfac_1, length, fraction, selected);
	}
	virtual double BarFractionAt(int pixels, int length)
	{
		return zx::MenuSliderFractionAt(pixels, length);
	}

	//=============================================================================
	int Draw(FOptionMenuDescriptor *desc, int y, int indent, bool selected)
	{
		// [TP] Support for graying
		drawLabel(indent, y, selected? OptionSettings.mFontColorSelection : OptionSettings.mFontColor, Selectable() == false );
		mDrawX = indent + CURSORSPACE;

		// [rc4l] Negative digits show no number at all.
		FString widest;
		if (mShowValue >= 0) widest.Format("%.*f", mShowValue, mMax);
		const int numberwidth = SmallFont->StringWidth(widest);
		mPlace = zx::ComputeSliderPlace(mDrawX, screen->GetWidth(), CleanXfac_1, numberwidth);

		// [rc4l] The pending value while a deferred drag is in progress, so the thumb follows the
		// cursor even though the CVAR has not been written yet.
		double shown = mDragging ? mPendingValue : GetSliderValue();
		const bool entering = DTextEnterMenu::Editing(mTyped);
		const bool number = !entering || mTyped[0] == 0 || zx::ComputeSliderTyped(mTyped, shown);

		// [rc4l] With no room for a number beside the bar, what is typed stands in the bar's place.
		const bool overbar = entering && !mPlace.numberFits;
		if (!overbar)
		{
			DrawBar(mDrawX, y, mPlace.length, zx::ComputeSliderFraction(shown, mMin, mMax), selected);
		}
		if (entering)
		{
			DTextEnterMenu::DrawMenuEntry(mTyped, overbar ? mDrawX + 3*CleanXfac_1 : mPlace.number, y, overbar ? mPlace.length : numberwidth + 2*zx::kMenuBoxSide,
				number ? zx::MenuBoxLook::Typing : zx::MenuBoxLook::Wrong);
		}
		else if (mShowValue >= 0 && mPlace.numberFits)
		{
			FString text = zx::ComputeSliderText(shown, mShowValue).c_str();
			if (mPlace.number + SmallFont->StringWidth(text) * CleanXfac_1 > screen->GetWidth()) text.Format("%.*f", mShowValue, shown);
			if (selected)
			{
				zx::DrawMenuBox(zx::MenuBoxLook::Chosen, mPlace.number - zx::kMenuBoxSide*CleanXfac_1, y,
					(MAX(numberwidth, SmallFont->StringWidth(text)) + 2*zx::kMenuBoxSide) * CleanXfac_1);
			}
			screen->DrawText(SmallFont, selected ? CR_WHITE : CR_DARKGRAY, mPlace.number, y, text, DTA_CleanNoMove_1, true, TAG_DONE);
		}
		return indent;
	}

	// [rc4l] Opens the number for typing, on the screen's letters for a controller.
	void OpenNumber(bool fromcontroller)
	{
		S_Sound (CHAN_VOICE | CHAN_UI, "menu/choose", snd_menuvolume, ATTN_NONE);
		mysnprintf(mOpened, countof(mOpened), "%s", zx::ComputeSliderEditText(GetSliderValue(), mShowValue).c_str());
		mysnprintf(mTyped, countof(mTyped), "%s", mOpened);
		DTextEnterMenu *input = new DTextEnterMenu(DMenu::CurrentMenu, mTyped, countof(mTyped), 2, fromcontroller);
		input->EditInPlace();
		M_ActivateMenu(input);
	}

	//=============================================================================
	bool MenuEvent (int mkey, bool fromcontroller)
	{
		if (mkey == MKEY_Enter && mShowValue >= 0)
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
				SetSliderValue(clamp(typed, mMin, mMax));
				S_Sound (CHAN_VOICE | CHAN_UI, "menu/change", snd_menuvolume, ATTN_NONE);
			}
			return true;
		}

		double value = GetSliderValue();

		if (mkey == MKEY_Left)
		{
			value -= mStep;
		}
		else if (mkey == MKEY_Right)
		{
			value += mStep;
		}
		else
		{
			return FOptionMenuItem::MenuEvent(mkey, fromcontroller);
		}
		SetSliderValue(clamp(value, mMin, mMax));
		S_Sound (CHAN_VOICE | CHAN_UI, "menu/change", snd_menuvolume, ATTN_NONE);
		return true;
	}

	bool MouseEvent(int type, int x, int y)
	{
		DOptionMenu *lm = static_cast<DOptionMenu*>(DMenu::CurrentMenu);
		if (type != DMenu::MOUSE_Click)
		{
			if (!lm->CheckFocus(this)) return false;
		}
		if (type == DMenu::MOUSE_Release)
		{
			lm->ReleaseFocus();
		}

		// [rc4l] A click on the number opens it.
		const bool overnumber = mShowValue >= 0 && mPlace.numberFits && x >= mPlace.number - 3*CleanXfac_1;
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
			if (x < mDrawX || x >= mDrawX + mPlace.length * CleanXfac_1) return true;
			mDragFrom = GetSliderValue();
		}

		double v = mMin + BarFractionAt(x - mDrawX, mPlace.length) * (mMax - mMin);
		v = zx::slidermousestep::ComputeSliderMouseValue(v, mMin, mMax, mMouseStep);	// [rc4l]

		// [rc4l] Held rather than written, for a slider whose CVAR resizes what we are drawing on.
		// See the note on mDeferApply.
		if (mDeferApply && type != DMenu::MOUSE_Release)
		{
			mDragging = true;
			mPendingValue = v;
		}
		else
		{
			mDragging = false;

			if (v != GetSliderValue())
			{
				SetSliderValue(v);
			}
			// [rc4l] Once a drag, when it is let go of.
			if (type == DMenu::MOUSE_Release && GetSliderValue() != mDragFrom)
			{
				S_Sound (CHAN_VOICE | CHAN_UI, "menu/change", snd_menuvolume, ATTN_NONE);
			}
		}

		if (type == DMenu::MOUSE_Click)
		{
			lm->SetFocus(this);
		}
		return true;
	}

	bool SetMouseStep(double step) override { mMouseStep = step; return true; }	// [rc4l]

	// [TP]
	enum { SLIDER_MAXIMUM = 0x40001 };
	bool SetValue( int i, int value )
	{
		if ( i == SLIDER_MAXIMUM )
		{
			mMax = value;
			return true;
		}
		else
		{
			return false;
		}
	}
};

//=============================================================================
//
//
//
//=============================================================================

class FOptionMenuSliderCVar : public FOptionMenuSliderBase
{
	FBaseCVar *mCVar;
public:
	FOptionMenuSliderCVar(const char *label, const char *menu, double min, double max, double step, int showval, bool deferApply = false)
		: FOptionMenuSliderBase(label, min, max, step, showval, menu, deferApply) // [TP] Added menu parameter
	{
		mCVar = FindCVar(menu, NULL);
	}

	double GetSliderValue()
	{
		if (mCVar != NULL)
		{
			return mCVar->GetGenericRep(CVAR_Float).Float;
		}
		else
		{
			return 0;
		}
	}

	void SetSliderValue(double val)
	{
		if (mCVar != NULL)
		{
			UCVarValue value;
			value.Float = (float)val;
			mCVar->SetGenericRep(value, CVAR_Float);
		}
	}

	// [TP]
	bool IsServerCVar() const override
	{
		return mCVar && mCVar->IsServerCVar();
	}
};

//=============================================================================
//
//
//
//=============================================================================

class FOptionMenuSliderVar : public FOptionMenuSliderBase
{
	float *mPVal;
public:

	FOptionMenuSliderVar(const char *label, float *pVal, double min, double max, double step, int showval)
		: FOptionMenuSliderBase(label, min, max, step, showval)
	{
		mPVal = pVal;
	}

	double GetSliderValue()
	{
		return *mPVal;
	}

	void SetSliderValue(double val)
	{
		*mPVal = (float)val;
	}
};

//=============================================================================
//
// // Edit a key binding, Action is the CCMD to bind
//
//=============================================================================

class FOptionMenuItemColorPicker : public FOptionMenuItem
{
	FColorCVar *mCVar;
public:

	enum
	{
		CPF_RESET = 0x20001,
	};

	FOptionMenuItemColorPicker(const char *label, const char *menu)
		: FOptionMenuItem(label, menu)
	{
		FBaseCVar *cv = FindCVar(menu, NULL);
		if (cv != NULL && cv->GetRealType() == CVAR_Color)
		{
			mCVar = (FColorCVar*)cv;
		}
		else mCVar = NULL;
	}

	//=============================================================================
	int Draw(FOptionMenuDescriptor *desc, int y, int indent, bool selected)
	{
		drawLabel(indent, y, selected? OptionSettings.mFontColorSelection : OptionSettings.mFontColor);

		if (mCVar != NULL)
		{
			int box_x = indent + CURSORSPACE;
			int box_y = y + CleanYfac_1;
			screen->Clear (box_x, box_y, box_x + 32*CleanXfac_1, box_y + OptionSettings.mLinespacing*CleanYfac_1,
				-1, (uint32)*mCVar | 0xff000000);
		}
		return indent;
	}

	bool SetValue(int i, int v)
	{
		if (i == CPF_RESET && mCVar != NULL)
		{
			mCVar->ResetToDefault();
			return true;
		}
		return false;
	}

	bool Activate()
	{
		if (mCVar != NULL)
		{
			S_Sound (CHAN_VOICE | CHAN_UI, "menu/choose", snd_menuvolume, ATTN_NONE);
			DMenu *picker = StartPickerMenu(DMenu::CurrentMenu, mLabel, mCVar);
			if (picker != NULL)
			{
				M_ActivateMenu(picker);
				return true;
			}
		}
		return false;
	}

	// [TP]
	bool IsServerCVar() const override
	{
		return mCVar && mCVar->IsServerCVar();
	}
};

class FOptionMenuScreenResolutionLine : public FOptionMenuItem
{
	FString mResTexts[3];
	int mSelection;
	int mHighlight;
	int mMaxValid;
public:

	enum
	{
		SRL_INDEX = 0x30000,
		SRL_SELECTION = 0x30003,
		SRL_HIGHLIGHT = 0x30004,
	};

	FOptionMenuScreenResolutionLine(const char *action)
		: FOptionMenuItem("", action)
	{
		mSelection = 0;
		mHighlight = -1;
	}

	bool SetValue(int i, int v)
	{
		if (i == SRL_SELECTION)
		{
			mSelection = v;
			return true;
		}
		else if (i == SRL_HIGHLIGHT)
		{
			mHighlight = v;
			return true;
		}
		return false;
	}

	bool GetValue(int i, int *v)
	{
		if (i == SRL_SELECTION)
		{
			*v = mSelection;
			return true;
		}
		return false;
	}

	bool SetString(int i, const char *newtext)
	{
		if (i >= SRL_INDEX && i <= SRL_INDEX+2) 
		{
			mResTexts[i-SRL_INDEX] = newtext;
			if (mResTexts[0].IsEmpty()) mMaxValid = -1;
			else if (mResTexts[1].IsEmpty()) mMaxValid = 0;
			else if (mResTexts[2].IsEmpty()) mMaxValid = 1;
			else mMaxValid = 2;
			return true;
		}
		return false;
	}

	bool GetString(int i, char *s, int len)
	{
		if (i >= SRL_INDEX && i <= SRL_INDEX+2) 
		{
			strncpy(s, mResTexts[i-SRL_INDEX], len-1);
			s[len-1] = 0;
			return true;
		}
		return false;
	}

	bool MenuEvent (int mkey, bool fromcontroller)
	{
		if (mkey == MKEY_Left)
		{
			if (--mSelection < 0) mSelection = mMaxValid;
			S_Sound (CHAN_VOICE | CHAN_UI, "menu/cursor", snd_menuvolume, ATTN_NONE);
			return true;
		}
		else if (mkey == MKEY_Right)
		{
			if (++mSelection > mMaxValid) mSelection = 0;
			S_Sound (CHAN_VOICE | CHAN_UI, "menu/cursor", snd_menuvolume, ATTN_NONE);
			return true;
		}
		else 
		{
			return FOptionMenuItem::MenuEvent(mkey, fromcontroller);
		}
		return false;
	}

	bool MouseEvent(int type, int x, int y)
	{
		int colwidth = screen->GetWidth() / 3;
		mSelection = x / colwidth;
		return FOptionMenuItem::MouseEvent(type, x, y);
	}

	bool Activate()
	{
		S_Sound (CHAN_VOICE | CHAN_UI, "menu/choose", snd_menuvolume, ATTN_NONE);
		M_SetVideoMode();
		return true;
	}

	int Draw(FOptionMenuDescriptor *desc, int y, int indent, bool selected)
	{
		int colwidth = screen->GetWidth() / 3;
		EColorRange color;

		for (int x = 0; x < 3; x++)
		{
			if (selected && mSelection == x)
				color = OptionSettings.mFontColorSelection;
			else if (x == mHighlight)
				color = OptionSettings.mFontColorHighlight;
			else
				color = OptionSettings.mFontColorValue;

			screen->DrawText (SmallFont, color, colwidth * x + 20 * CleanXfac_1, y, mResTexts[x], DTA_CleanNoMove_1, true, TAG_DONE);
		}
		return colwidth * mSelection + 20 * CleanXfac_1 - CURSORSPACE;
	}

	bool Selectable()
	{
		return mMaxValid >= 0;
	}
};

// -------------------------------------------------------------------------------------------------
// [TP] Begin Zandronum-specific widgets
//

#include "team.h"
#include "v_text.h"

//=============================================================================
//
// [TP] FOptionMenuFieldBase
//
// Base class for input fields
//
//=============================================================================

class FOptionMenuFieldBase : public FOptionMenuItem
{
public:
	FOptionMenuFieldBase ( const char* label, const char* menu, const char* graycheck ) :
		FOptionMenuItem ( label, menu ),
		mCVar ( FindCVar( mAction, NULL )),
		mGrayCheck (( graycheck && strlen( graycheck )) ? FindCVar( graycheck, NULL ) : NULL ) {}

	const char* GetCVarString()
	{
		if ( mCVar == NULL )
			return "";

		return mCVar->GetGenericRep( CVAR_String ).String;
	}

	virtual FString Represent()
	{
		return GetCVarString();
	}

	int Draw ( FOptionMenuDescriptor*, int y, int indent, bool selected ) override
	{
		bool grayed = ( Selectable() == false );
		drawLabel( indent, y, selected ? OptionSettings.mFontColorSelection : OptionSettings.mFontColor, grayed );
		int overlay = grayed? MAKEARGB( 96, 48, 0, 0 ) : 0;

		screen->DrawText( SmallFont, OptionSettings.mFontColorValue, indent + CURSORSPACE, y,
			Represent().GetChars(), DTA_CleanNoMove_1, true, DTA_ColorOverlay, overlay, TAG_DONE );
		return indent;
	}

	bool GetString ( int i, char* s, int len ) override
	{
		if ( i == 0 )
		{
			strncpy( s, GetCVarString(), len );
			s[len - 1] = '\0';
			return true;
		}

		return false;
	}

	bool SetString ( int i, const char* s ) override
	{
		if ( i == 0 )
		{
			if ( mCVar )
			{
				UCVarValue vval;
				vval.String = s;
				mCVar->SetGenericRep( vval, CVAR_String );
			}

			return true;
		}

		return false;
	}

	bool IsServerCVar() const override
	{
		return mCVar && mCVar->IsServerCVar();
	}

	bool Selectable() override
	{
		return ( mGrayCheck == NULL || mGrayCheck->GetGenericRep( CVAR_Bool ).Bool )
			&& FOptionMenuItem::Selectable();
	}

protected:
	// Action is a CVar in this class and derivatives.
	FBaseCVar* mCVar;
	FBaseCVar* mGrayCheck;
};

//=============================================================================
//
// [TP] FOptionMenuTextField
//
// A text input field widget, for use with string CVars.
//
//=============================================================================

class FOptionMenuTextField : public FOptionMenuFieldBase
{
public:
	FOptionMenuTextField ( const char *label, const char* menu, const char* graycheck ) :
		FOptionMenuFieldBase ( label, menu, graycheck ),
		mEntering ( false ) {}

	int Draw ( FOptionMenuDescriptor *desc, int y, int indent, bool selected ) override
	{
		if ( !DTextEnterMenu::Editing( mEditName ))
			return FOptionMenuFieldBase::Draw( desc, y, indent, selected );

		drawLabel( indent, y, OptionSettings.mFontColorSelection );
		DTextEnterMenu::DrawMenuEntry( mEditName, indent + CURSORSPACE, y, 120, zx::MenuBoxLook::Typing );
		return indent;
	}

	bool MenuEvent ( int mkey, bool fromcontroller )
	{
		if ( mkey == MKEY_Enter )
		{
			S_Sound( CHAN_VOICE | CHAN_UI, "menu/choose", snd_menuvolume, ATTN_NONE );
			mysnprintf( mEditName, countof( mEditName ), "%s", GetCVarString() );
			mEntering = true;
			DMenu* input = new DTextEnterMenu ( DMenu::CurrentMenu, mEditName, sizeof mEditName, 2, fromcontroller );
			M_ActivateMenu( input );
			return true;
		}
		else if ( mkey == MKEY_Input )
		{
			if ( mCVar )
			{
				UCVarValue vval;
				vval.String = mEditName;
				mCVar->SetGenericRep( vval, CVAR_String );
			}

			mEntering = false;
			return true;
		}
		else if ( mkey == MKEY_Abort )
		{
			mEntering = false;
			return true;
		}

		return FOptionMenuItem::MenuEvent( mkey, fromcontroller );
	}

	bool MouseEvent ( int type, int x, int y ) override
	{
		const bool used = FOptionMenuFieldBase::MouseEvent( type, x, y );
		DTextEnterMenu::TakeWhole( mEditName );
		return used;
	}

private:
	bool mEntering;
	char mEditName[128];
};

//=============================================================================
//
// [TP] FOptionMenuNumberField
//
// A numeric input field widget, for use with number CVars where sliders are inappropriate (i.e.
// where the user is interested in the exact value specifically)
//
//=============================================================================

class FOptionMenuNumberField : public FOptionMenuFieldBase
{
public:
	FOptionMenuNumberField ( const char *label, const char* menu, float minimum, float maximum,
		float step, const char* graycheck )
		: FOptionMenuFieldBase ( label, menu, graycheck ),
		mMinimum ( minimum ),
		mMaximum ( maximum ),
		mStep ( step )
	{
		if ( mMaximum <= mMinimum )
			swapvalues( mMinimum, mMaximum );

		if ( mStep <= 0 )
			mStep = 1;
	}

	bool MenuEvent ( int mkey, bool fromcontroller )
	{
		if ( mCVar )
		{
			float value = mCVar->GetGenericRep( CVAR_Float ).Float;

			if ( mkey == MKEY_Left )
			{
				value -= mStep;

				if ( value < mMinimum )
					value = mMaximum;
			}
			else if ( mkey == MKEY_Right || mkey == MKEY_Enter )
			{
				value += mStep;

				if ( value > mMaximum )
					value = mMinimum;
			}
			else
				return FOptionMenuItem::MenuEvent( mkey, fromcontroller );

			UCVarValue vval;
			vval.Float = value;
			mCVar->SetGenericRep( vval, CVAR_Float );
			S_Sound( CHAN_VOICE | CHAN_UI, "menu/change", snd_menuvolume, ATTN_NONE );
		}

		return true;
	}

private:
	float mMinimum;
	float mMaximum;
	float mStep;
};

//=============================================================================
//
// [TP] FOptionMenuCustomOptionField
//
// Base class for more specialized option fields.
//
//=============================================================================

class FOptionMenuCustomOptionField : public FOptionMenuFieldBase
{
public:
	FOptionMenuCustomOptionField ( const char* label, const char* menu ) :
		FOptionMenuFieldBase ( label, menu, NULL ) {}

	virtual bool IsValid ( int ) = 0;
	virtual FString RepresentOption ( int ) = 0;
	virtual int Maximum() = 0;

	// [TP] Seeks the value forwards or backwards. Returns true if it was possible to find a new
	// player. Can return false if there are no players (not in a game)
	bool Seek ( bool forward )
	{
		if ( mCVar )
		{
			int step = forward ? 1 : -1;
			int const startValue = mCVar->GetGenericRep( CVAR_Int ).Int;
			int newValue = startValue;
			int const end = Maximum();

			do
			{
				newValue += step;

				if ( newValue < 0 )
					newValue = end - 1;

				if ( newValue >= end )
					newValue = 0;
			}
			while (( IsValid( newValue ) == false ) && ( newValue != startValue ));

			if ( newValue == startValue )
				return false;

			UCVarValue vval;
			vval.Int = newValue;
			mCVar->SetGenericRep( vval, CVAR_Int );
		}

		return true;
	}

	bool MenuEvent ( int mkey, bool fromcontroller )
	{
		if ( mkey == MKEY_Left || mkey == MKEY_Right || mkey == MKEY_Enter )
		{
			if ( Seek( mkey != MKEY_Left ))
				S_Sound( CHAN_VOICE | CHAN_UI, "menu/change", snd_menuvolume, ATTN_NONE );

			return true;
		}

		return FOptionMenuItem::MenuEvent( mkey, fromcontroller );
	}

	FString Represent()
	{
		if ( mCVar )
		{
			int i = mCVar->GetGenericRep( CVAR_Int ).Int;

			if ( IsValid( i ))
				return RepresentOption( i );
		}

		return "Unknown";
	}
};

//=============================================================================
//
// [TP] FOptionMenuPlayerField
//
// Selects a player. Cannot be a derivative of the Option widgets because it
// needs to be able to skip non-existing players.
//
//=============================================================================

class FOptionMenuPlayerField : public FOptionMenuCustomOptionField
{
	bool mAllowBots;
	bool mAllowSelf;

public:
	FOptionMenuPlayerField ( const char* label, const char* menu, bool allowBots, bool allowSelf ) :
		FOptionMenuCustomOptionField ( label, menu ),
		mAllowBots ( allowBots ),
		mAllowSelf ( allowSelf ) {}

	bool IsValid ( int player )
	{
		if (( player < 0 )
			|| ( player >= MAXPLAYERS )
			|| ( playeringame[player] == false ))
		{
			return false;
		}

		if (( mAllowSelf == false ) && ( player == consoleplayer ))
			return false;

		return mAllowBots || ( players[player].bIsBot == false );
	}

	FString RepresentOption ( int playerId )
	{
		return players[playerId].userinfo.GetName();
	}

	int Maximum()
	{
		return MAXPLAYERS;
	}
};

//=============================================================================
//
// [TP] FOptionMenuTeamField
//
// Selects a team (similar reasoning as with FOptionMenuPlayerField)
//
//=============================================================================

class FOptionMenuTeamField : public FOptionMenuCustomOptionField
{
public:
	FOptionMenuTeamField()
		: FOptionMenuCustomOptionField ( "Team", "menu_jointeamidx" ) {}

	bool IsValid ( int teamId )
	{
		return TEAM_CheckIfValid( teamId ) || ( unsigned ( teamId ) == teams.Size() );
	}

	FString RepresentOption ( int teamId )
	{
		if ( static_cast<unsigned>( teamId ) >= teams.Size() )
			return "Random";

		FString result = "\\c";
		result += teams[teamId].TextColor;
		result += teams[teamId].Name;
		V_ColorizeString( result );
		return result;
	}

	int Maximum()
	{
		return teams.Size() + 1;
	}
};

//=============================================================================
//
// [TP] FOptionMenuPlayerClassField
//
// Selects a player class.
//
//=============================================================================

EXTERN_CVAR( Int, menu_jointeamidx )

class FOptionMenuPlayerClassField : public FOptionMenuCustomOptionField
{
public:
	FOptionMenuPlayerClassField()
		: FOptionMenuCustomOptionField ( "Class", "menu_joinclassidx" ) {}

	bool IsValid ( int classId )
	{
		// [BB] The random class is always a valid choice.
		// [SB] ..except when NoRandomPlayerClass is enabled in MAPINFO.
		if ( !gameinfo.norandomplayerclass && classId == ( Maximum() - 1 ) )
			return true;

		// [EP] Temporary spots require no other limitation.
		if ( !TEAM_ShouldJoinTeam() )
			return true;

		return TEAM_IsClassAllowedForTeam( classId, menu_jointeamidx );
	}

	int Maximum()
	{
		return PlayerClasses.Size() + ( gameinfo.norandomplayerclass ? 0 : 1 );
	}

	FString RepresentOption ( int classId )
	{
		if ( !gameinfo.norandomplayerclass && classId == ( Maximum() - 1 ) )
			return "Random";
		else
			return GetPrintableDisplayName( PlayerClasses[classId].Type );
	}
};

//=============================================================================
//
// [BB] FOptionMenuServerBrowserLine
//
//=============================================================================

class FOptionMenuServerBrowserLine : public FOptionMenuItem
{
	int mSlotNum;
public:

	FOptionMenuServerBrowserLine( const int slotNum )
		: FOptionMenuItem ( "" )
	{
		mSlotNum = slotNum;
	}

	bool Activate();
	int Draw(FOptionMenuDescriptor *desc, int y, int indent, bool selected);
	bool Selectable();
	bool MenuEvent (int mkey, bool fromcontroller);
};

//=============================================================================
//
// [AK] FOptionMenuMicTestBar
//
//=============================================================================

class FOptionMenuMicTestBar : public FOptionMenuItem
{
	FTexture *mBarTexture;
	bool grayed;

	void DrawBar( const DWORD color, const int x, const int y, const float percentage = 1.0f );

public:
	FOptionMenuMicTestBar( const char *label ) :
		FOptionMenuItem( label, "MicTestBar" ),
		mBarTexture( TexMan.FindTexture( "MICBAR" )),
		grayed( false ) { }

	virtual bool Activate( void );
	virtual void Ticker( void );
	virtual int Draw( FOptionMenuDescriptor *desc, int y, int indent, bool selected );
	virtual bool Selectable( void );
};

//
// [TP] End of Zandronum-specific option menu widgets
// -------------------------------------------------------------------------------------------------
