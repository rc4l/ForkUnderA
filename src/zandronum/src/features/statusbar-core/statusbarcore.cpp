// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Ported from uzdoom@da81b347eaa009b5a88a1aaf1d4b9406ffacc05f: src/common/statusbar/base_sbar.cpp, the status bar core on FUA's canvas.

#include "features/statusbar-core/statusbarcore.h"

#include <algorithm>

#include "v_video.h"
#include "v_palette.h"
#include "v_font.h"
#include "v_text.h"
#include "r_data/r_translate.h"
#include "features/draw2d/record.h"
#include "features/statusbar-core/computation/statusbarcore_compute.h"

using namespace zx::sbarcore;

IMPLEMENT_CLASS(DHUDFont)
IMPLEMENT_CLASS(DStatusBarCore)

void DStatusBarCore::SetSize(int reltop, int hres, int vres, int hhres, int hvres)
{
	ComputeValidResolution(hres, vres);
	BaseRelTop = reltop;
	BaseSBarHorizontalResolution = hres;
	BaseSBarVerticalResolution = vres;
	BaseHUDHorizontalResolution = hhres < 0 ? hres : hhres;
	BaseHUDVerticalResolution = hvres < 0 ? vres : hvres;
	SetDrawSize(reltop, hres, vres);
}

void DStatusBarCore::SetDrawSize(int reltop, int hres, int vres)
{
	ComputeValidResolution(hres, vres);
	RelTop = reltop;
	HorizontalResolution = hres;
	VirticalResolution = vres;
	if (screen != nullptr)
	{
		const float ratio = ActiveRatio(screen->GetWidth(), screen->GetHeight());
		int x, y;
		ComputeCleanFactors(hres, vres, screen->GetWidth(), screen->GetHeight(), AspectTallerThanWide(ratio), AspectMultiplier(ratio), x, y);
		defaultScale = { double(x), double(y) };
	}
	SetScale();
}

void DStatusBarCore::SetScale()
{
	ComputeValidResolution(HorizontalResolution, VirticalResolution);
	if (screen == nullptr) return;
	const BarScale bar = ComputeBarScale(screen->GetWidth(), screen->GetHeight(), HorizontalResolution, VirticalResolution, RelTop);
	BarX = bar.StX;
	BarY = bar.StY;
	SBarTop = bar.SBarTop;
	SBarScale = { bar.ScaleX, bar.ScaleY };
}

void DStatusBarCore::BeginStatusBar(int resW, int resH, int relTop, bool forceScaled)
{
	SetDrawSize(relTop < 0 ? BaseRelTop : relTop, resW < 0 ? BaseSBarHorizontalResolution : resW, resH < 0 ? BaseSBarVerticalResolution : resH);
	ForcedScale = forceScaled;
	fullscreenOffsets = false;
}

void DStatusBarCore::BeginHUD(int resW, int resH, double alpha, bool forceScaled)
{
	SetDrawSize(RelTop, resW < 0 ? BaseHUDHorizontalResolution : resW, resH < 0 ? BaseHUDVerticalResolution : resH);
	Alpha = alpha;
	ForcedScale = forceScaled;
	CompleteBorder = false;
	fullscreenOffsets = true;
}

void DStatusBarCore::StatusbarToRealCoords(double &x, double &y, double &w, double &h) const
{
	if (SBarScale.X == -1 || ForcedScale)
	{
		int hres = HorizontalResolution, vres = VirticalResolution;
		ComputeValidResolution(hres, vres);
		if (screen != nullptr) screen->VirtualToRealCoords(x, y, w, h, hres, vres, true, true);
		return;
	}
	ComputeBarPlace({ BarX, BarY, SBarTop, SBarScale.X, SBarScale.Y }, x, y, w, h);
}

void DStatusBarCore::TransformRect(double &x, double &y, double &w, double &h, int flags) const
{
	flags = ComputeAutoAlign(flags, x, y);
	x += drawOffset.X;
	y += drawOffset.Y;
	if (!fullscreenOffsets) StatusbarToRealCoords(x, y, w, h);
	else ComputeFullscreenPlace(flags, screen->GetWidth(), screen->GetHeight(), SBarScale.X, SBarScale.Y, x, y, w, h);
}

// [rc4l] The clip edges a status bar draw keeps to: the screen, narrowed by a script's clip rectangle (features/draw2d).
static void DrawClip(int &left, int &top, int &right, int &bottom)
{
	left = 0;
	top = 0;
	right = screen->GetWidth();
	bottom = screen->GetHeight();
	int x, y, w, h;
	if (!zx::draw2d::ScriptClip(x, y, w, h)) return;
	left = std::max(left, x);
	top = std::max(top, y);
	right = std::min(right, x + w);
	bottom = std::min(bottom, y + h);
}

void DStatusBarCore::DrawGraphic(FTextureID texture, double x, double y, int flags, double alpha, double boxwidth, double boxheight, double scaleX, double scaleY,
	int style, uint32 color, int translation, double clipwidth)
{
	if (!texture.isValid()) return;
	FTexture *tex = (flags & DI_DONTANIMATE) ? TexMan[texture] : TexMan(texture);
	if (tex != nullptr) DrawGraphic(tex, x, y, flags, alpha, boxwidth, boxheight, scaleX, scaleY, style, color, translation, clipwidth);
}

// [rc4l] FUA's canvas has no DTA_Color or DTA_FlipY, so a graphic's colour multiply and vertical mirror go unused.
void DStatusBarCore::DrawGraphic(FTexture *tex, double x, double y, int flags, double alpha, double boxwidth, double boxheight, double scaleX, double scaleY,
	int style, uint32, int translation, double clipwidth)
{
	ItemBox box = ComputeItemBox(tex->GetScaledWidthDouble(), tex->GetScaledHeightDouble(), tex->GetScaledLeftOffsetDouble(), tex->GetScaledTopOffsetDouble(),
		boxwidth, boxheight, scaleX, scaleY, flags);
	flags = ComputeAutoAlign(flags, x, y);
	alpha *= Alpha;
	if (alpha <= 0) return;
	x += drawOffset.X;
	y += drawOffset.Y;
	ComputeItemAnchor(flags, box, x, y);
	if (!fullscreenOffsets) StatusbarToRealCoords(x, y, box.W, box.H);
	else ComputeFullscreenPlace(flags, screen->GetWidth(), screen->GetHeight(), SBarScale.X, SBarScale.Y, x, y, box.W, box.H);

	int left, top, right, bottom;
	DrawClip(left, top, right, bottom);
	if (clipwidth >= 0) right = std::min(right, int(x + box.W * clipwidth));
	FRenderStyle renderStyle;
	renderStyle = ERenderStyle((flags & DI_ALPHAMAPPED) ? STYLE_Shaded : (style >= 0 && style < STYLE_Count ? style : STYLE_Translucent));
	screen->DrawTexture(tex, x, y,
		DTA_TopOffset, 0,
		DTA_LeftOffset, 0,
		DTA_DestWidthF, box.W,
		DTA_DestHeightF, box.H,
		DTA_ClipLeft, left,
		DTA_ClipTop, top,
		DTA_ClipRight, right,
		DTA_ClipBottom, bottom,
		DTA_Translation, translation != 0 ? TranslationToTable(translation) : (FRemapTable *)nullptr,
		DTA_ColorOverlay, (flags & DI_DIM) ? MAKEARGB(170, 0, 0, 0) : 0,
		DTA_Alpha, int(alpha * 65536.),
		DTA_AlphaChannel, (flags & DI_ALPHAMAPPED) != 0,
		DTA_FillColor, (flags & DI_ALPHAMAPPED) ? 0 : -1,
		DTA_FlipX, (flags & DI_MIRROR) != 0,
		DTA_RenderStyle, renderStyle.AsDWORD,
		TAG_DONE);
}

// [rc4l] A line's width as UZDoom's StringWidth with a spacing gives it: every glyph a cell wide when monospaced, else its width and the spacing.
static double LineWidth(FFont *font, const FString &text, int spacing, bool monospaced)
{
	double width = 0;
	const BYTE *str = (const BYTE *)text.GetChars();
	while (*str != '\0')
	{
		const int ch = *str++;
		if (ch == TEXTCOLOR_ESCAPE)
		{
			V_ParseFontColor(str, CR_UNTRANSLATED, CR_UNTRANSLATED);
			continue;
		}
		width += monospaced ? spacing : font->GetCharWidth(ch) + spacing;
	}
	return width;
}

void DStatusBarCore::DrawString(FFont *font, const FString &text, double x, double y, int flags, double alpha, int translation, int spacing, int monospacing,
	int shadowX, int shadowY, double scaleX, double scaleY, int style)
{
	const bool monospaced = monospacing != Mono_Off;
	flags = ComputeAutoAlign(flags, x, y);
	x -= ComputeTextAlignShift(flags, LineWidth(font, text, spacing, monospaced)) * scaleX;

	double scaleHX = 1., scaleHY = 1.;
	if (fullscreenOffsets)
	{
		scaleHX = SBarScale.X;
		scaleHY = SBarScale.Y;
		shadowX *= int(scaleHX);
		shadowY *= int(scaleHY);
	}
	alpha *= Alpha;
	const EColorRange boldTranslation = EColorRange(translation ? translation - 1 : NumTextColors - 1);
	int fontcolor = translation;
	FRenderStyle renderStyle;
	renderStyle = ERenderStyle(style >= 0 && style < STYLE_Count ? style : STYLE_Translucent);
	int left, top, right, bottom;
	DrawClip(left, top, right, bottom);

	const BYTE *str = (const BYTE *)text.GetChars();
	while (*str != '\0')
	{
		const int ch = *str++;
		if (ch == ' ')
		{
			x += (monospaced ? spacing : font->GetSpaceWidth() + spacing) * scaleX;
			continue;
		}
		if (ch == TEXTCOLOR_ESCAPE)
		{
			const EColorRange newColor = V_ParseFontColor(str, translation, boldTranslation);
			if (newColor != CR_UNDEFINED) fontcolor = newColor;
			continue;
		}
		int width;
		FTexture *c = font->GetChar(ch, &width);
		if (c == nullptr) continue;
		width += font->GetDefaultKerning();
		const double leftOffset = c->GetScaledLeftOffsetDouble();
		if (!monospaced) x += leftOffset * scaleX + 1;

		double rx = x + drawOffset.X, ry = y + drawOffset.Y;
		double rw = c->GetScaledWidthDouble(), rh = c->GetScaledHeightDouble();
		rx += ComputeCellShift(monospacing, spacing, rw);
		if (!fullscreenOffsets) StatusbarToRealCoords(rx, ry, rw, rh);
		else ComputeFullscreenPlace(flags, screen->GetWidth(), screen->GetHeight(), scaleHX, scaleHY, rx, ry, rw, rh);
		rw *= scaleX;
		rh *= scaleY;

		if ((shadowX != 0 || shadowY != 0) && !(flags & DI_NOSHADOW))
		{
			screen->DrawTexture(c, rx + shadowX, ry + shadowY,
				DTA_DestWidthF, rw, DTA_DestHeightF, rh,
				DTA_Alpha, int(alpha * 0.4 * 65536.), DTA_FillColor, 0,
				DTA_ClipLeft, left, DTA_ClipTop, top, DTA_ClipRight, right, DTA_ClipBottom, bottom,
				TAG_DONE);
		}
		screen->DrawTexture(c, rx, ry,
			DTA_DestWidthF, rw, DTA_DestHeightF, rh,
			DTA_Translation, font->GetColorTranslation(EColorRange(fontcolor)),
			DTA_Alpha, int(alpha * 65536.),
			DTA_RenderStyle, renderStyle.AsDWORD,
			DTA_ClipLeft, left, DTA_ClipTop, top, DTA_ClipRight, right, DTA_ClipBottom, bottom,
			TAG_DONE);
		x += ComputeGlyphAdvance(monospaced, spacing, width, leftOffset, scaleX);
	}
}

void DStatusBarCore::Fill(uint32 color, double x, double y, double w, double h, int flags)
{
	const PalEntry pe(color);
	const double alpha = pe.a * Alpha / 255;
	if (alpha <= 0) return;
	TransformRect(x, y, w, h, flags);
	const PixelRect r = ComputePixelRect(x, y, w, h);
	screen->Dim(pe, float(alpha), r.X, r.Y, r.W, r.H);
}

void DStatusBarCore::SetClipRect(double x, double y, double w, double h, int flags)
{
	TransformRect(x, y, w, h, flags);
	const PixelRect r = ComputePixelRect(x, y, w, h);
	zx::draw2d::SetScriptClip(r.X, r.Y, r.W, r.H);
}
