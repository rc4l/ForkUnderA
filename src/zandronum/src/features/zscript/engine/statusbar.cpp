// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] UZDoom's StatusBarCore, HUDFont, BaseStatusBar and HUDMessageBase natives on FUA's status bar (features/statusbar-core), and the ui overrides its C++ virtuals run.

#include <optional>
#include <vector>

#include "c_cvars.h"
#include "doomstat.h"
#include "v_video.h"
#include "v_font.h"
#include "v_text.h"
#include "textures/textures.h"
#include "g_shared/a_pickups.h"
#include "g_shared/sbar.h"
#include "features/statusbar-core/computation/statusbarcore_compute.h"

// [rc4l] DECORATE's action macro of the same name, which the engine headers bring; these natives are the VM's.
#undef DEFINE_ACTION_FUNCTION

#include "features/zscript/vm/vm.h"
#include "features/zscript/interface/overrides.h"
#include "features/zscript/engine/screen.h"

EXTERN_CVAR(Bool, st_scale)

namespace zs {

namespace {

// [rc4l] The ui overrides running now, so the native Super a script override calls runs the C++ virtual and not the override again.
struct RunningOverride
{
	DObject *Self;
	EScriptOverride Which;
};

std::vector<RunningOverride> Running;

FTextureID ScriptTextureID(int texid)
{
	return ::FNullTextureID() + texid;
}

} // namespace

bool RunUiOverride(DObject *self, EScriptOverride which, std::initializer_list<OverrideArg> args, int *result)
{
	for (const RunningOverride &running : Running) if (running.Self == self && running.Which == which) return false;

	VMValue params[8];
	FString strings[8];
	int count = 0;
	params[count++] = VMValue(self);
	for (const OverrideArg &arg : args)
	{
		switch (arg.kind)
		{
		case OverrideArg::Int: params[count] = VMValue(arg.i); break;
		case OverrideArg::Float: params[count] = VMValue(arg.f); break;
		case OverrideArg::Pointer: params[count] = VMValue(const_cast<void *>(arg.p)); break;
		case OverrideArg::String:
			strings[count] = arg.s;
			params[count] = VMValue(&strings[count]);
			break;
		}
		count++;
	}
	UiBaseScope mark(self, which);
	std::optional<ScriptDrawScope> scope;
	if (which & (SO_SBarDraw | SO_MsgDraw | SO_MenuDrawer)) scope.emplace();
	VMReturn ret(result);
	CallOverride(self, which, params, count, result != nullptr ? &ret : nullptr, result != nullptr ? 1 : 0);
	return true;
}

UiBaseScope::UiBaseScope(DObject *self, EScriptOverride which)
{
	Running.push_back({ self, which });
}

UiBaseScope::~UiBaseScope()
{
	Running.pop_back();
}

DObject *CreateScriptStatusBar(const char *className)
{
	PClass *cls = PClass::FindClass(className);
	if (cls == nullptr)
	{
		Printf(TEXTCOLOR_RED "Unknown status bar class \"%s\"\n", className);
		return nullptr;
	}
	// [rc4l] FUA's own status bars are C++ and made by their factories; only a script's class is made here.
	if (!cls->IsDescendantOf(RUNTIME_CLASS(DBaseStatusBar)) || !cls->bRuntimeClass)
	{
		Printf(TEXTCOLOR_RED "Status bar class \"%s\" is not a script class derived from BaseStatusBar\n", className);
		return nullptr;
	}
	return cls->CreateNew();
}

void StatusBarCreated(DObject *bar)
{
	UiOverride(bar, SO_SBarInit);
}

// StatusBarCore ----------------------------------------------------------------

DEFINE_FIELD(DStatusBarCore, Alpha)
DEFINE_FIELD(DStatusBarCore, drawOffset)
DEFINE_FIELD(DStatusBarCore, drawClip)
DEFINE_FIELD(DStatusBarCore, fullscreenOffsets)
DEFINE_FIELD(DStatusBarCore, RelTop)
DEFINE_FIELD(DStatusBarCore, HorizontalResolution)
DEFINE_FIELD_NAMED(DStatusBarCore, VirticalResolution, VerticalResolution)
DEFINE_FIELD(DStatusBarCore, CompleteBorder)
DEFINE_FIELD(DStatusBarCore, defaultScale)

DEFINE_ACTION_FUNCTION(DStatusBarCore, FormatNumber)
{
	PARAM_PROLOGUE;
	PARAM_INT(number);
	PARAM_INT(minsize);
	PARAM_INT(maxsize);
	PARAM_INT(flags);
	PARAM_STRING(prefix);
	ACTION_RETURN_STRING(FString(zx::sbarcore::ComputeFormatNumber(number, minsize, maxsize, flags, prefix.GetChars()).c_str()));
}

// [rc4l] Four doubles back, as the coordinate natives return them.
static int ReturnRect(VMReturn *ret, int numret, double x, double y, double w, double h)
{
	const double values[4] = { x, y, w, h };
	for (int i = 0; i < numret && i < 4; i++) ret[i].SetFloat(values[i]);
	return numret < 4 ? numret : 4;
}

DEFINE_ACTION_FUNCTION(DStatusBarCore, StatusbarToRealCoords)
{
	PARAM_SELF_PROLOGUE(DStatusBarCore);
	PARAM_FLOAT(x);
	PARAM_FLOAT(y);
	PARAM_FLOAT(w);
	PARAM_FLOAT(h);
	self->StatusbarToRealCoords(x, y, w, h);
	return ReturnRect(ret, numret, x, y, w, h);
}

DEFINE_ACTION_FUNCTION(DStatusBarCore, TransformRect)
{
	PARAM_SELF_PROLOGUE(DStatusBarCore);
	PARAM_FLOAT(x);
	PARAM_FLOAT(y);
	PARAM_FLOAT(w);
	PARAM_FLOAT(h);
	PARAM_INT(flags);
	if (screen != nullptr) self->TransformRect(x, y, w, h, flags);
	return ReturnRect(ret, numret, x, y, w, h);
}

// [rc4l] DrawTexture and DrawImage, which differ only in how they name the texture.
static void DrawGraphicNative(DStatusBarCore *self, FTextureID texture, int paramnum, VM_ARGS)
{
	PARAM_FLOAT_AT(paramnum + 1, x);
	PARAM_FLOAT_AT(paramnum + 2, y);
	PARAM_INT_AT(paramnum + 3, flags);
	PARAM_FLOAT_AT(paramnum + 4, alpha);
	PARAM_FLOAT_AT(paramnum + 5, w);
	PARAM_FLOAT_AT(paramnum + 6, h);
	PARAM_FLOAT_AT(paramnum + 7, scaleX);
	PARAM_FLOAT_AT(paramnum + 8, scaleY);
	PARAM_INT_AT(paramnum + 9, style);
	PARAM_INT_AT(paramnum + 10, color);
	PARAM_INT_AT(paramnum + 11, translation);
	PARAM_FLOAT_AT(paramnum + 12, clipwidth);
	RequireDrawScope();
	self->DrawGraphic(texture, x, y, flags, alpha, w, h, scaleX, scaleY, style, uint32(color), translation, clipwidth);
}

DEFINE_ACTION_FUNCTION(DStatusBarCore, DrawTexture)
{
	PARAM_SELF_PROLOGUE(DStatusBarCore);
	PARAM_INT(texid);
	DrawGraphicNative(self, ScriptTextureID(texid), paramnum, VM_ARGS_NAMES);
	return 0;
}

DEFINE_ACTION_FUNCTION(DStatusBarCore, DrawImage)
{
	PARAM_SELF_PROLOGUE(DStatusBarCore);
	PARAM_STRING(name);
	DrawGraphicNative(self, ::TexMan.CheckForTexture(name.GetChars(), FTexture::TEX_Any, FTextureManager::TEXMAN_TryAny), paramnum, VM_ARGS_NAMES);
	return 0;
}

DEFINE_ACTION_FUNCTION(DStatusBarCore, DrawString)
{
	PARAM_SELF_PROLOGUE(DStatusBarCore);
	PARAM_OBJECT(font, DHUDFont);
	PARAM_STRING(text);
	PARAM_FLOAT(x);
	PARAM_FLOAT(y);
	PARAM_INT(flags);
	PARAM_INT(translation);
	PARAM_FLOAT(alpha);
	PARAM_INT(wrapwidth);
	PARAM_INT(linespacing);
	PARAM_FLOAT(scaleX);
	PARAM_FLOAT(scaleY);
	PARAM_INT(pt);
	PARAM_INT(style);
	if (font == nullptr || font->mFont == nullptr) ThrowAbortException(X_READ_NIL, nullptr);
	RequireDrawScope();
	// [rc4l] FUA's fonts have no player translation, so pt goes unused.
	(void)pt;
	flags = zx::sbarcore::ComputeAutoAlign(flags, x, y);
	if (wrapwidth <= 0)
	{
		self->DrawString(font->mFont, text, x, y, flags, alpha, translation, font->mSpacing, font->mMonospacing, font->mShadowX, font->mShadowY, scaleX, scaleY, style);
		return 0;
	}
	FBrokenLines *lines = V_BreakLines(font->mFont, int(wrapwidth * scaleX), text.GetChars(), true);
	for (FBrokenLines *line = lines; line != nullptr && line->Width >= 0; line++)
	{
		self->DrawString(font->mFont, line->Text, x, y, flags, alpha, translation, font->mSpacing, font->mMonospacing, font->mShadowX, font->mShadowY, scaleX, scaleY, style);
		y += (font->mFont->GetHeight() + linespacing) * scaleY;
	}
	V_FreeBrokenLines(lines);
	return 0;
}

DEFINE_ACTION_FUNCTION(DStatusBarCore, Fill)
{
	PARAM_SELF_PROLOGUE(DStatusBarCore);
	PARAM_INT(color);
	PARAM_FLOAT(x);
	PARAM_FLOAT(y);
	PARAM_FLOAT(w);
	PARAM_FLOAT(h);
	PARAM_INT(flags);
	RequireDrawScope();
	self->Fill(uint32(color), x, y, w, h, flags);
	return 0;
}

DEFINE_ACTION_FUNCTION(DStatusBarCore, SetClipRect)
{
	PARAM_SELF_PROLOGUE(DStatusBarCore);
	PARAM_FLOAT(x);
	PARAM_FLOAT(y);
	PARAM_FLOAT(w);
	PARAM_FLOAT(h);
	PARAM_INT(flags);
	RequireDrawScope();
	self->SetClipRect(x, y, w, h, flags);
	return 0;
}

// [rc4l] A size change of FUA's status bar also moves the view's bottom edge, which its C++ placement keeps.
static void ResizeView(DStatusBarCore *self)
{
	if (self->IsKindOf(RUNTIME_CLASS(DBaseStatusBar))) static_cast<DBaseStatusBar *>(self)->SetScaled(st_scale);
	setsizeneeded = true;
}

DEFINE_ACTION_FUNCTION(DStatusBarCore, SetSize)
{
	PARAM_SELF_PROLOGUE(DStatusBarCore);
	PARAM_INT(reltop);
	PARAM_INT(hres);
	PARAM_INT(vres);
	PARAM_INT(hhres);
	PARAM_INT(hvres);
	self->SetSize(reltop, hres, vres, hhres, hvres);
	ResizeView(self);
	return 0;
}

DEFINE_ACTION_FUNCTION(DStatusBarCore, GetHUDScale)
{
	PARAM_SELF_PROLOGUE(DStatusBarCore);
	ACTION_RETURN_VEC2(DVector2(self->SBarScale.X, self->SBarScale.Y));
}

DEFINE_ACTION_FUNCTION(DStatusBarCore, BeginStatusBar)
{
	PARAM_SELF_PROLOGUE(DStatusBarCore);
	PARAM_BOOL(forceScaled);
	PARAM_INT(resW);
	PARAM_INT(resH);
	PARAM_INT(relTop);
	self->BeginStatusBar(resW, resH, relTop, forceScaled);
	return 0;
}

DEFINE_ACTION_FUNCTION(DStatusBarCore, BeginHUD)
{
	PARAM_SELF_PROLOGUE(DStatusBarCore);
	PARAM_FLOAT(alpha);
	PARAM_BOOL(forceScaled);
	PARAM_INT(resW);
	PARAM_INT(resH);
	self->BeginHUD(resW, resH, alpha, forceScaled);
	return 0;
}

// HUDFont ----------------------------------------------------------------------

DEFINE_FIELD(DHUDFont, mFont)

DEFINE_ACTION_FUNCTION(DHUDFont, Create)
{
	PARAM_PROLOGUE;
	PARAM_POINTER(font, FFont);
	PARAM_INT(spacing);
	PARAM_INT(monospacing);
	PARAM_INT(shadowX);
	PARAM_INT(shadowY);
	ACTION_RETURN_OBJECT(new DHUDFont(font, spacing, monospacing, shadowX, shadowY));
}

// BaseStatusBar ----------------------------------------------------------------

DEFINE_FIELD(DBaseStatusBar, Centering)
DEFINE_FIELD(DBaseStatusBar, FixedOrigin)
DEFINE_FIELD_FIXED(DBaseStatusBar, CrosshairSize, CrosshairSize)
DEFINE_FIELD_FIXED(DBaseStatusBar, Displacement, Displacement)
DEFINE_FIELD(DBaseStatusBar, CPlayer)
DEFINE_FIELD(DBaseStatusBar, ShowLog)

DEFINE_GLOBAL_NAMED(::StatusBar, StatusBar)

DEFINE_ACTION_FUNCTION(DBaseStatusBar, AttachMessage)
{
	PARAM_SELF_PROLOGUE(DBaseStatusBar);
	PARAM_OBJECT(msg, DHUDMessageBase);
	PARAM_UINT(id);
	PARAM_INT(layer);
	if (msg == nullptr) ThrowAbortException(X_READ_NIL, nullptr);
	self->AttachMessage(msg, id, layer);
	return 0;
}

DEFINE_ACTION_FUNCTION(DBaseStatusBar, DetachMessage)
{
	PARAM_SELF_PROLOGUE(DBaseStatusBar);
	PARAM_OBJECT(msg, DHUDMessageBase);
	ACTION_RETURN_OBJECT(msg != nullptr ? self->DetachMessage(msg) : nullptr);
}

DEFINE_ACTION_FUNCTION(DBaseStatusBar, DetachMessageID)
{
	PARAM_SELF_PROLOGUE(DBaseStatusBar);
	PARAM_UINT(id);
	ACTION_RETURN_OBJECT(self->DetachMessage(uint32(id)));
}

DEFINE_ACTION_FUNCTION(DBaseStatusBar, DetachAllMessages)
{
	PARAM_SELF_PROLOGUE(DBaseStatusBar);
	self->DetachAllMessages();
	return 0;
}

DEFINE_ACTION_FUNCTION(DBaseStatusBar, UpdateScreenGeometry)
{
	PARAM_SELF_PROLOGUE(DBaseStatusBar);
	ResizeView(self);
	return 0;
}

DEFINE_ACTION_FUNCTION(DBaseStatusBar, Tick)
{
	PARAM_SELF_PROLOGUE(DBaseStatusBar);
	UiBaseScope base(self, SO_SBarTick);
	self->Tick();
	return 0;
}

DEFINE_ACTION_FUNCTION(DBaseStatusBar, ScreenSizeChanged)
{
	PARAM_SELF_PROLOGUE(DBaseStatusBar);
	UiBaseScope base(self, SO_SBarScreenSizeChanged);
	self->ScreenSizeChanged();
	return 0;
}

DEFINE_ACTION_FUNCTION(DBaseStatusBar, ReceivedWeapon)
{
	PARAM_SELF_PROLOGUE(DBaseStatusBar);
	PARAM_OBJECT(weapon, AWeapon);
	UiBaseScope base(self, SO_SBarReceivedWeapon);
	self->ReceivedWeapon(weapon);
	return 0;
}

DEFINE_ACTION_FUNCTION(DBaseStatusBar, SetMugShotState)
{
	PARAM_SELF_PROLOGUE(DBaseStatusBar);
	PARAM_STRING(name);
	PARAM_BOOL(waitTillDone);
	PARAM_BOOL(reset);
	UiBaseScope base(self, SO_SBarSetMugShotState);
	self->SetMugShotState(name.GetChars(), waitTillDone, reset);
	return 0;
}

DEFINE_ACTION_FUNCTION(DBaseStatusBar, RefreshBackground)
{
	PARAM_SELF_PROLOGUE(DBaseStatusBar);
	RequireDrawScope();
	self->RefreshBackground();
	return 0;
}

DEFINE_ACTION_FUNCTION(DBaseStatusBar, DrawCrosshair)
{
	PARAM_SELF_PROLOGUE(DBaseStatusBar);
	RequireDrawScope();
	self->DrawCrosshair();
	return 0;
}

DEFINE_ACTION_FUNCTION(DBaseStatusBar, GetTopOfStatusBar)
{
	PARAM_SELF_PROLOGUE(DBaseStatusBar);
	ACTION_RETURN_INT(self->SBarTop);
}

DEFINE_ACTION_FUNCTION(DBaseStatusBar, GetInventoryIcon)
{
	PARAM_PROLOGUE;
	PARAM_OBJECT(item, AInventory);
	PARAM_INT(flags);
	bool applyScale = false;
	const FTextureID icon = item != nullptr ? ::GetInventoryIcon(item, DWORD(flags), &applyScale) : FNullTextureID();
	if (numret >= 1) ret[0].SetInt(icon.GetIndex());
	if (numret >= 2) ret[1].SetInt(applyScale);
	return numret < 2 ? numret : 2;
}

// HUDMessageBase ---------------------------------------------------------------

DEFINE_ACTION_FUNCTION(DHUDMessageBase, Tick)
{
	PARAM_SELF_PROLOGUE(DHUDMessageBase);
	UiBaseScope base(self, SO_MsgTick);
	ACTION_RETURN_BOOL(self->Tick());
}

DEFINE_ACTION_FUNCTION(DHUDMessageBase, ScreenSizeChanged)
{
	PARAM_SELF_PROLOGUE(DHUDMessageBase);
	UiBaseScope base(self, SO_MsgScreenSizeChanged);
	self->ScreenSizeChanged();
	return 0;
}

DEFINE_ACTION_FUNCTION(DHUDMessageBase, Draw)
{
	PARAM_SELF_PROLOGUE(DHUDMessageBase);
	PARAM_INT(bottom);
	PARAM_INT(visibility);
	RequireDrawScope();
	UiBaseScope base(self, SO_MsgDraw);
	self->Draw(bottom, visibility);
	return 0;
}

} // namespace zs
