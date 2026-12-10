// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Ported from uzdoom@da81b347eaa009b5a88a1aaf1d4b9406ffacc05f: src/common/statusbar/base_sbar.cpp.

#include "features/statusbar-core/computation/statusbarcore_compute.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstdlib>

namespace zx {
namespace sbarcore {

std::string ComputeFormatNumber(int number, int minsize, int maxsize, int flags, const std::string &prefix)
{
	static const int maxvals[] = { 1, 9, 99, 999, 9999, 99999, 999999, 9999999, 99999999, 999999999 };

	if (number == 0 && (flags & FNF_WHENNOTZERO)) return "";
	// [rc4l] UZDoom's bounds: the lower one a digit shorter than the upper.
	if (maxsize > 0 && maxsize < 10) number = std::min(std::max(number, -maxvals[maxsize - 1]), maxvals[maxsize]);
	char text[64];
	if (minsize <= 1) snprintf(text, sizeof(text), "%d", number);
	else if (flags & FNF_FILLZEROS) snprintf(text, sizeof(text), "%0*d", std::min(minsize, 40), number);
	else snprintf(text, sizeof(text), "%*d", std::min(minsize, 40), number);
	return prefix + text;
}

void ComputeValidResolution(int &hres, int &vres)
{
	if (hres == 0) hres = 320;
	if (vres == 0) vres = 200;
}

void ComputeCleanFactors(int designW, int designH, int realW, int realH, bool tallerThanWide, int aspectMultiplier, int &cleanX, int &cleanY)
{
	const int cwidth = tallerThanWide ? realW : realW * aspectMultiplier / 48;
	const int cheight = tallerThanWide ? realH * aspectMultiplier / 48 : realH;
	// [rc4l] Whichever of the aspect-corrected and the real size makes the two factors closer.
	const int cx1 = std::max(cwidth / designW, 1);
	const int cy1 = std::max(cheight / designH, 1);
	const int cx2 = std::max(realW / designW, 1);
	const int cy2 = std::max(realH / designH, 1);
	if (std::abs(cx1 - cy1) <= std::abs(cx2 - cy2) || std::max(cx1, cx2) >= 4)
	{
		cleanX = cx1;
		cleanY = cy1;
	}
	else
	{
		cleanX = cx2;
		cleanY = cy2;
	}
	cleanX = cleanY = std::min(cleanX, cleanY);
}

BarScale ComputeBarScale(int screenW, int screenH, int hres, int vres, int relTop)
{
	ComputeValidResolution(hres, vres);
	double refaspect = hres / double(vres);
	if ((hres == 320 && vres == 200) || (hres == 640 && vres == 400)) refaspect = 4. / 3.;
	const double screenaspect = screenW / double(screenH);
	double refw, refh;
	if (screenaspect < refaspect)
	{
		refw = screenW;
		refh = screenW / refaspect;
	}
	else
	{
		refh = screenH;
		refw = screenH * refaspect;
	}
	BarScale bar;
	// [rc4l] UZDoom's RoundHalfEven, which the default rounding mode is.
	bar.StX = int(std::nearbyint((screenW - refw) / 2));
	bar.StY = int(std::nearbyint(screenH - refh));
	bar.SBarTop = int(int64_t(vres - relTop) * screenH / vres);
	bar.ScaleX = refw / hres;
	bar.ScaleY = refh / vres;
	return bar;
}

int ComputeAutoAlign(int flags, double x, double y)
{
	if (flags & DI_SCREEN_MANUAL_ALIGN) return flags;
	return flags | (x < 0 ? DI_SCREEN_RIGHT : DI_SCREEN_LEFT) | (y < 0 ? DI_SCREEN_BOTTOM : DI_SCREEN_TOP);
}

ItemBox ComputeItemBox(double texW, double texH, double texLeft, double texTop, double boxW, double boxH, double scaleX, double scaleY, int flags)
{
	const double width = texW * scaleX;
	const double height = texH * scaleY;
	// [rc4l] UZDoom scales both offsets by the vertical scale.
	const double left = texLeft * scaleY;
	const double top = texTop * scaleY;
	if (boxW <= 0 && boxH <= 0) return { width, height, left, top };
	if (flags & DI_FORCEFILL) return { boxW, boxH, 0, 0 };

	double scale1 = 1., scale2 = 1.;
	if (boxW > 0 && (boxW < width || (flags & DI_FORCESCALE))) scale1 = boxW / width;
	if (boxH != -1 && (boxH < height || (flags & DI_FORCESCALE))) scale2 = boxH / height;
	if (flags & DI_FORCESCALE)
	{
		if (boxW <= 0 || (boxH > 0 && scale2 < scale1)) scale1 = scale2;
	}
	else scale1 = std::min(scale1, scale2);
	return { width * scale1, height * scale1, left * scale1, top * scale1 };
}

void ComputeItemAnchor(int flags, const ItemBox &box, double &x, double &y)
{
	if (flags & DI_ITEM_RELCENTER)
	{
		x -= box.W / 2 + ((flags & DI_MIRROR) ? -box.Left : box.Left);
		y -= box.H / 2 + ((flags & DI_MIRRORY) ? -box.Top : box.Top);
		return;
	}
	switch (flags & DI_ITEM_HMASK)
	{
	case DI_ITEM_HCENTER: x -= box.W / 2; break;
	case DI_ITEM_RIGHT: x -= box.W; break;
	case DI_ITEM_HOFFSET: x -= box.Left; break;
	default: break;
	}
	switch (flags & DI_ITEM_VMASK)
	{
	case DI_ITEM_VCENTER: y -= box.H / 2; break;
	case DI_ITEM_BOTTOM: y -= box.H; break;
	case DI_ITEM_VOFFSET: y -= box.Top; break;
	default: break;
	}
}

void ComputeFullscreenPlace(int flags, int screenW, int screenH, double scaleX, double scaleY, double &x, double &y, double &w, double &h)
{
	double orgx = 0, orgy = 0;
	switch (flags & DI_SCREEN_HMASK)
	{
	case DI_SCREEN_HCENTER: orgx = screenW / 2; break;
	case DI_SCREEN_RIGHT: orgx = screenW; break;
	default: break;
	}
	switch (flags & DI_SCREEN_VMASK)
	{
	case DI_SCREEN_VCENTER: orgy = screenH / 2; break;
	case DI_SCREEN_BOTTOM: orgy = screenH; break;
	default: break;
	}
	x = x * scaleX + orgx;
	y = y * scaleY + orgy;
	w *= scaleX;
	h *= scaleY;
}

void ComputeBarPlace(const BarScale &bar, double &x, double &y, double &w, double &h)
{
	x = bar.StX + x * bar.ScaleX;
	y = bar.StY + y * bar.ScaleY;
	w *= bar.ScaleX;
	h *= bar.ScaleY;
}

PixelRect ComputePixelRect(double x, double y, double w, double h)
{
	const int x1 = int(x);
	const int y1 = int(y);
	return { x1, y1, int(x + w - x1), int(y + h - y1) };
}

double ComputeTextAlignShift(int flags, double width)
{
	switch (flags & DI_TEXT_ALIGN)
	{
	case DI_TEXT_ALIGN_RIGHT: return width;
	case DI_TEXT_ALIGN_CENTER: return width / 2;
	default: return 0;
	}
}

double ComputeCellShift(int monospacing, int spacing, double glyphW)
{
	if (monospacing == Mono_CellCenter) return (spacing - glyphW) / 2;
	if (monospacing == Mono_CellRight) return spacing - glyphW;
	return 0;
}

bool ComputeUseStatusBarClass(bool hasClass, int classFile, int statusbarFile, int sbarinfoFile)
{
	return hasClass && classFile >= statusbarFile && classFile >= sbarinfoFile;
}

double ComputeGlyphAdvance(bool monospaced, int spacing, int width, double leftOffset, double scaleX)
{
	return monospaced ? spacing * scaleX : (double(width) + spacing - leftOffset) * scaleX - 1;
}

} // namespace sbarcore
} // namespace zx
