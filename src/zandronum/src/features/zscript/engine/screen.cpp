// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] UZDoom's Screen, Font and TexMan natives on FUA's canvas, fonts and texture manager, for script ui code.

#include "doomstat.h"
#include "r_main.h"
#include "v_video.h"
#include "v_font.h"
#include "v_palette.h"
#include "gstrings.h"
#include "textures/textures.h"
#include "r_data/r_translate.h"
#include "r_data/renderstyle.h"
#include "features/draw2d/record.h"

// [rc4l] DECORATE's action macro of the same name, which the engine headers bring; these natives are the VM's.
#undef DEFINE_ACTION_FUNCTION

#include "features/zscript/vm/vm.h"
#include "features/zscript/computation/scriptdrawtags_compute.h"
#include "features/zscript/engine/screen.h"

namespace zs {

// [rc4l] The FUA tags the script table names, held to the engine's enum.
static_assert(DTA_Base + kFuaDestWidth == DTA_DestWidth && DTA_Base + kFuaAlpha == DTA_Alpha && DTA_Base + kFuaTranslation == DTA_Translation, "draw tags out of step");
static_assert(DTA_Base + kFuaScaleYNoMove == DTA_ScaleYNoMove && DTA_Base + kFuaFlipX == DTA_FlipX && DTA_Base + kFuaShadow == DTA_Shadow, "draw tags out of step");
static_assert(DTA_Base + kFuaClipRight == DTA_ClipRight && DTA_Base + kFuaHUDRules == DTA_HUDRules && DTA_Base + kFuaKeepRatio == DTA_KeepRatio, "draw tags out of step");
static_assert(DTA_Base + kFuaColorOverlay == DTA_ColorOverlay && DTA_Base + kFuaFullscreen == DTA_Fullscreen && DTA_Base + kFuaDestHeightF == DTA_DestHeightF, "draw tags out of step");
static_assert(DTA_Base + kFuaWindowRightF == DTA_WindowRightF && DTA_Base + kFuaCellY == DTA_CellY && DTA_Base + kFuaRenderStyle == DTA_RenderStyle, "draw tags out of step");

void RequireDrawScope()
{
	if (!zx::draw2d::ScriptDrawsOpen() || screen == nullptr) ThrowAbortException(X_OTHER, "Attempt to draw to screen outside a draw function");
}

namespace {

// [rc4l] A script TextureID is FUA's texture index, through its animation when asked.
FTexture *ScriptTexture(int texid, bool animate)
{
	if (texid <= 0 || texid >= ::TexMan.NumTextures()) return nullptr;
	const ::FTextureID id = ::FNullTextureID() + texid;
	return animate ? ::TexMan(id) : ::TexMan[id];
}

// [rc4l] A script draw's tags, UZDoom's numbers read as FUA's (scriptdrawtags_compute), behind the clip rectangle Screen.SetClipRect set.
class ScriptDrawTags : public FDrawTags
{
public:
	ScriptDrawTags(VMValue *args, int count, const uint8_t *reginfo) : Args(args), Count(count), Reginfo(reginfo) {}

	uint32 Next()
	{
		static const uint32 clipTags[4] = { DTA_ClipLeft, DTA_ClipTop, DTA_ClipRight, DTA_ClipBottom };
		if (ClipIndex == 0) ClipSet = zx::draw2d::ScriptClip(ClipX, ClipY, ClipW, ClipH);
		if (ClipSet && ClipIndex < 4)
		{
			Current = { 0, ScriptTagKind::Plain };
			ClipPending = ClipIndex;
			return clipTags[ClipIndex++];
		}
		ClipPending = -1;
		while (Index < Count)
		{
			const int tag = TakeInt();
			if (tag == TAG_DONE) break;
			Current = ComputeScriptDrawTag(unsigned(tag) - unsigned(DTA_Base));
			if (Current.kind != ScriptTagKind::Skip) return DTA_Base + Current.fua;
			if (Index < Count) Index++;
		}
		Index = Count;
		return TAG_DONE;
	}

	int Int()
	{
		if (ClipPending >= 0) return ClipValue();
		return Index < Count ? TakeInt() : 0;
	}

	double Double()
	{
		if (Index >= Count) return 0;
		const bool isFloat = Reginfo[Index] == REGT_FLOAT;
		const VMValue &v = Take("float");
		return isFloat ? v.f : double(v.i);
	}

	uint32 Dword()
	{
		if (ClipPending >= 0) return uint32(ClipValue());
		if (Index >= Count) return 0;
		const int value = TakeInt();
		if (Current.kind != ScriptTagKind::LegacyStyle) return uint32(value);
		FRenderStyle style;
		style = (value >= 0 && value < STYLE_Count) ? ERenderStyle(value) : STYLE_Normal;
		return style.AsDWORD;
	}

	zx::draw2d::TagFixed Fixed()
	{
		return zx::draw2d::TagFixed(ComputeScriptTagFixed(Double()));
	}

	void *Pointer()
	{
		if (Index >= Count) return nullptr;
		const int value = TakeInt();
		return Current.kind == ScriptTagKind::Translation ? TranslationToTable(value) : nullptr;
	}

	void Rewind()
	{
		Index = 0;
		ClipIndex = 0;
		ClipPending = -1;
	}

private:
	const VMValue &Take(const char *expected)
	{
		if (Reginfo[Index] != REGT_INT && Reginfo[Index] != REGT_FLOAT) ThrowAbortException(X_OTHER, "Invalid parameter in draw function, %s expected", expected);
		return Args[Index++];
	}

	int TakeInt()
	{
		if (Reginfo[Index] != REGT_INT) ThrowAbortException(X_OTHER, "Invalid parameter in draw function, int expected");
		return Args[Index++].i;
	}

	int ClipValue() const
	{
		// [rc4l] Left, top, right and bottom from the rectangle's corner and size.
		switch (ClipPending)
		{
		case 0: return ClipX;
		case 1: return ClipY;
		case 2: return ClipX + ClipW;
		default: return ClipY + ClipH;
		}
	}

	VMValue *Args;
	int Count;
	const uint8_t *Reginfo;
	int Index = 0;
	int ClipIndex = 0;
	int ClipPending = -1;
	bool ClipSet = false;
	int ClipX = 0, ClipY = 0, ClipW = 0, ClipH = 0;
	ScriptDrawTag Current = { 0, ScriptTagKind::Skip };
};

} // namespace

ScriptDrawScope::ScriptDrawScope()
{
	zx::draw2d::BeginScriptDraws();
}

ScriptDrawScope::~ScriptDrawScope()
{
	zx::draw2d::EndScriptDraws();
}

// Screen ----------------------------------------------------------------------

DEFINE_ACTION_FUNCTION(_Screen, GetWidth)
{
	PARAM_PROLOGUE;
	ACTION_RETURN_INT(screen != nullptr ? screen->GetWidth() : 0);
}

DEFINE_ACTION_FUNCTION(_Screen, GetHeight)
{
	PARAM_PROLOGUE;
	ACTION_RETURN_INT(screen != nullptr ? screen->GetHeight() : 0);
}

DEFINE_ACTION_FUNCTION(_Screen, GetAspectRatio)
{
	PARAM_PROLOGUE;
	ACTION_RETURN_FLOAT(screen != nullptr ? ActiveRatio(screen->GetWidth(), screen->GetHeight()) : 4. / 3.);
}

DEFINE_ACTION_FUNCTION(_Screen, PaletteColor)
{
	PARAM_PROLOGUE;
	PARAM_INT(index);
	ACTION_RETURN_INT(int(uint32_t(GPalette.BaseColors[index & 255])));
}

DEFINE_ACTION_FUNCTION(_Screen, Clear)
{
	PARAM_PROLOGUE;
	PARAM_INT(x1);
	PARAM_INT(y1);
	PARAM_INT(x2);
	PARAM_INT(y2);
	PARAM_INT(color);
	PARAM_INT(palcolor);
	RequireDrawScope();
	screen->Clear(x1, y1, x2, y2, palcolor, uint32(color));
	return 0;
}

DEFINE_ACTION_FUNCTION(_Screen, ClearScreen)
{
	PARAM_PROLOGUE;
	PARAM_INT(color);
	RequireDrawScope();
	screen->Clear(0, 0, screen->GetWidth(), screen->GetHeight(), -1, uint32(color));
	return 0;
}

DEFINE_ACTION_FUNCTION(_Screen, Dim)
{
	PARAM_PROLOGUE;
	PARAM_INT(color);
	PARAM_FLOAT(amount);
	PARAM_INT(x1);
	PARAM_INT(y1);
	PARAM_INT(w);
	PARAM_INT(h);
	RequireDrawScope();
	screen->Dim(PalEntry(uint32(color)), float(amount), x1, y1, w, h);
	return 0;
}

DEFINE_ACTION_FUNCTION(_Screen, DrawTexture)
{
	PARAM_PROLOGUE;
	PARAM_INT(texid);
	PARAM_BOOL(animate);
	PARAM_FLOAT(x);
	PARAM_FLOAT(y);
	PARAM_VA_POINTER(va_reginfo)
	RequireDrawScope();
	ScriptDrawTags tags(param + 4, numparam - 5, va_reginfo + 4);
	FTexture *tex = ScriptTexture(texid, animate);
	if (tex != nullptr) screen->DrawTextureTags(tex, x, y, tags);
	return 0;
}

DEFINE_ACTION_FUNCTION(_Screen, DrawText)
{
	PARAM_PROLOGUE;
	PARAM_POINTER_NOT_NULL(font, FFont);
	PARAM_INT(cr);
	PARAM_FLOAT(x);
	PARAM_FLOAT(y);
	PARAM_STRING(text);
	PARAM_VA_POINTER(va_reginfo)
	RequireDrawScope();
	ScriptDrawTags tags(param + 5, numparam - 6, va_reginfo + 5);
	screen->DrawTextTags(font, cr, x, y, text.GetChars(), tags);
	return 0;
}

DEFINE_ACTION_FUNCTION(_Screen, DrawChar)
{
	PARAM_PROLOGUE;
	PARAM_POINTER_NOT_NULL(font, FFont);
	PARAM_INT(cr);
	PARAM_FLOAT(x);
	PARAM_FLOAT(y);
	PARAM_INT(chr);
	PARAM_VA_POINTER(va_reginfo)
	RequireDrawScope();
	ScriptDrawTags tags(param + 5, numparam - 6, va_reginfo + 5);
	const char text[2] = { char(chr), 0 };
	screen->DrawTextTags(font, cr, x, y, text, tags);
	return 0;
}

// [rc4l] FUA's canvas draws lines one pixel wide at full opacity, so a line's alpha and thickness go unused.
DEFINE_ACTION_FUNCTION(_Screen, DrawLine)
{
	PARAM_PROLOGUE;
	PARAM_FLOAT(x0);
	PARAM_FLOAT(y0);
	PARAM_FLOAT(x1);
	PARAM_FLOAT(y1);
	PARAM_INT(color);
	RequireDrawScope();
	screen->DrawLine(int(x0), int(y0), int(x1), int(y1), -1, uint32(color));
	return 0;
}

DEFINE_ACTION_FUNCTION(_Screen, DrawThickLine)
{
	PARAM_PROLOGUE;
	PARAM_FLOAT(x0);
	PARAM_FLOAT(y0);
	PARAM_FLOAT(x1);
	PARAM_FLOAT(y1);
	PARAM_FLOAT(thickness);
	PARAM_INT(color);
	RequireDrawScope();
	screen->DrawLine(int(x0), int(y0), int(x1), int(y1), -1, uint32(color));
	return 0;
}

DEFINE_ACTION_FUNCTION(_Screen, DrawLineFrame)
{
	PARAM_PROLOGUE;
	PARAM_INT(color);
	PARAM_INT(x0);
	PARAM_INT(y0);
	PARAM_INT(w);
	PARAM_INT(h);
	PARAM_INT(thickness);
	RequireDrawScope();
	if (thickness < 1) thickness = 1;
	screen->Clear(x0, y0, x0 + w, y0 + thickness, -1, uint32(color));
	screen->Clear(x0, y0 + h - thickness, x0 + w, y0 + h, -1, uint32(color));
	screen->Clear(x0, y0 + thickness, x0 + thickness, y0 + h - thickness, -1, uint32(color));
	screen->Clear(x0 + w - thickness, y0 + thickness, x0 + w, y0 + h - thickness, -1, uint32(color));
	return 0;
}

DEFINE_ACTION_FUNCTION(_Screen, VirtualToRealCoords)
{
	PARAM_PROLOGUE;
	PARAM_FLOAT(x);
	PARAM_FLOAT(y);
	PARAM_FLOAT(w);
	PARAM_FLOAT(h);
	PARAM_FLOAT(vw);
	PARAM_FLOAT(vh);
	PARAM_BOOL(vbottom);
	PARAM_BOOL(handleaspect);
	if (screen != nullptr) screen->VirtualToRealCoords(x, y, w, h, vw, vh, vbottom, handleaspect);
	if (numret >= 1) ret[0].SetVector2(DVector2(x, y));
	if (numret >= 2) ret[1].SetVector2(DVector2(w, h));
	return numret < 2 ? numret : 2;
}

DEFINE_ACTION_FUNCTION(_Screen, SetClipRect)
{
	PARAM_PROLOGUE;
	PARAM_INT(x);
	PARAM_INT(y);
	PARAM_INT(w);
	PARAM_INT(h);
	zx::draw2d::SetScriptClip(x, y, w, h);
	return 0;
}

DEFINE_ACTION_FUNCTION(_Screen, ClearClipRect)
{
	PARAM_PROLOGUE;
	zx::draw2d::ClearScriptClip();
	return 0;
}

DEFINE_ACTION_FUNCTION(_Screen, GetClipRect)
{
	PARAM_PROLOGUE;
	int values[4] = { 0, 0, screen ? screen->GetWidth() : 0, screen ? screen->GetHeight() : 0 };
	zx::draw2d::ScriptClip(values[0], values[1], values[2], values[3]);
	for (int i = 0; i < numret && i < 4; i++) ret[i].SetInt(values[i]);
	return numret < 4 ? numret : 4;
}

DEFINE_ACTION_FUNCTION(_Screen, GetViewWindow)
{
	PARAM_PROLOGUE;
	const int values[4] = { viewwindowx, viewwindowy, viewwidth, viewheight };
	for (int i = 0; i < numret && i < 4; i++) ret[i].SetInt(values[i]);
	return numret < 4 ? numret : 4;
}

// [rc4l] A texture's size and offsets in its scaled units, -1 for none, as UZDoom answers them.
static double TextureMeasure(int texid, bool animate, double (FTexture::*measure)())
{
	FTexture *tex = ScriptTexture(texid, animate);
	return tex != nullptr ? (tex->*measure)() : -1.;
}

DEFINE_ACTION_FUNCTION(_Screen, GetTextureWidth)
{
	PARAM_PROLOGUE;
	PARAM_INT(texid);
	PARAM_BOOL(animate);
	ACTION_RETURN_FLOAT(TextureMeasure(texid, animate, &FTexture::GetScaledWidthDouble));
}

DEFINE_ACTION_FUNCTION(_Screen, GetTextureHeight)
{
	PARAM_PROLOGUE;
	PARAM_INT(texid);
	PARAM_BOOL(animate);
	ACTION_RETURN_FLOAT(TextureMeasure(texid, animate, &FTexture::GetScaledHeightDouble));
}

DEFINE_ACTION_FUNCTION(_Screen, GetTextureLeftOffset)
{
	PARAM_PROLOGUE;
	PARAM_INT(texid);
	PARAM_BOOL(animate);
	ACTION_RETURN_FLOAT(TextureMeasure(texid, animate, &FTexture::GetScaledLeftOffsetDouble));
}

DEFINE_ACTION_FUNCTION(_Screen, GetTextureTopOffset)
{
	PARAM_PROLOGUE;
	PARAM_INT(texid);
	PARAM_BOOL(animate);
	ACTION_RETURN_FLOAT(TextureMeasure(texid, animate, &FTexture::GetScaledTopOffsetDouble));
}

// Font ------------------------------------------------------------------------

// [rc4l] A string as a font measures it, a $-name looked up in the string table first when asked.
static const char *Localized(const FString &text, bool localize)
{
	if (localize && text.Len() > 1 && text[0] == '$')
	{
		const char *found = ::GStrings[text.GetChars() + 1];
		if (found != nullptr) return found;
	}
	return text.GetChars();
}

DEFINE_ACTION_FUNCTION(FFont, GetCharWidth)
{
	PARAM_SELF_STRUCT_PROLOGUE(FFont);
	PARAM_INT(code);
	ACTION_RETURN_INT(self->GetCharWidth(code));
}

DEFINE_ACTION_FUNCTION(FFont, StringWidth)
{
	PARAM_SELF_STRUCT_PROLOGUE(FFont);
	PARAM_STRING(text);
	PARAM_BOOL(localize);
	ACTION_RETURN_INT(self->StringWidth(Localized(text, localize)));
}

DEFINE_ACTION_FUNCTION(FFont, GetHeight)
{
	PARAM_SELF_STRUCT_PROLOGUE(FFont);
	ACTION_RETURN_INT(self->GetHeight());
}

DEFINE_ACTION_FUNCTION(FFont, GetDefaultKerning)
{
	PARAM_SELF_STRUCT_PROLOGUE(FFont);
	ACTION_RETURN_INT(self->GetDefaultKerning());
}

DEFINE_ACTION_FUNCTION(FFont, GetCursor)
{
	PARAM_SELF_STRUCT_PROLOGUE(FFont);
	const char cursor[2] = { self->GetCursor(), 0 };
	ACTION_RETURN_STRING(FString(cursor));
}

DEFINE_ACTION_FUNCTION(FFont, FindFontColor)
{
	PARAM_PROLOGUE;
	PARAM_NAME(name);
	ACTION_RETURN_INT(int(V_FindFontColor(name)));
}

DEFINE_ACTION_FUNCTION(FFont, FindFont)
{
	PARAM_PROLOGUE;
	PARAM_NAME(name);
	ACTION_RETURN_POINTER(FFont::FindFont(name.GetChars()));
}

DEFINE_ACTION_FUNCTION(FFont, GetFont)
{
	PARAM_PROLOGUE;
	PARAM_NAME(name);
	ACTION_RETURN_POINTER(V_GetFont(name.GetChars()));
}

// TexMan ----------------------------------------------------------------------

DEFINE_ACTION_FUNCTION(_TexMan, CheckForTexture)
{
	PARAM_PROLOGUE;
	PARAM_STRING(name);
	PARAM_INT(usetype);
	PARAM_INT(flags);
	ACTION_RETURN_INT(::TexMan.CheckForTexture(name.GetChars(), usetype, flags).GetIndex());
}

DEFINE_ACTION_FUNCTION(_TexMan, GetName)
{
	PARAM_PROLOGUE;
	PARAM_INT(texid);
	FTexture *tex = ScriptTexture(texid, false);
	ACTION_RETURN_STRING(tex != nullptr ? tex->Name : FString());
}

DEFINE_ACTION_FUNCTION(_TexMan, GetSize)
{
	PARAM_PROLOGUE;
	PARAM_INT(texid);
	FTexture *tex = ScriptTexture(texid, false);
	const int values[2] = { tex != nullptr ? tex->GetWidth() : -1, tex != nullptr ? tex->GetHeight() : -1 };
	for (int i = 0; i < numret && i < 2; i++) ret[i].SetInt(values[i]);
	return numret < 2 ? numret : 2;
}

DEFINE_ACTION_FUNCTION(_TexMan, GetScaledSize)
{
	PARAM_PROLOGUE;
	PARAM_INT(texid);
	FTexture *tex = ScriptTexture(texid, false);
	ACTION_RETURN_VEC2(tex != nullptr ? DVector2(tex->GetScaledWidthDouble(), tex->GetScaledHeightDouble()) : DVector2(-1, -1));
}

DEFINE_ACTION_FUNCTION(_TexMan, GetScaledOffset)
{
	PARAM_PROLOGUE;
	PARAM_INT(texid);
	FTexture *tex = ScriptTexture(texid, false);
	ACTION_RETURN_VEC2(tex != nullptr ? DVector2(tex->GetScaledLeftOffsetDouble(), tex->GetScaledTopOffsetDouble()) : DVector2(-1, -1));
}

// Globals ---------------------------------------------------------------------

DEFINE_GLOBAL_NAMED(::SmallFont, smallfont)
DEFINE_GLOBAL_NAMED(::SmallFont2, smallfont2)
DEFINE_GLOBAL_NAMED(::BigFont, bigfont)
DEFINE_GLOBAL_NAMED(::ConFont, confont)
DEFINE_GLOBAL_NAMED(::IntermissionFont, intermissionfont)
DEFINE_GLOBAL_NAMED(::CleanXfac, CleanXFac)
DEFINE_GLOBAL_NAMED(::CleanYfac, CleanYFac)
DEFINE_GLOBAL_NAMED(::CleanWidth, CleanWidth)
DEFINE_GLOBAL_NAMED(::CleanHeight, CleanHeight)
DEFINE_GLOBAL_NAMED(::CleanXfac_1, CleanXFac_1)
DEFINE_GLOBAL_NAMED(::CleanYfac_1, CleanYFac_1)
DEFINE_GLOBAL_NAMED(::CleanWidth_1, CleanWidth_1)
DEFINE_GLOBAL_NAMED(::CleanHeight_1, CleanHeight_1)

} // namespace zs
