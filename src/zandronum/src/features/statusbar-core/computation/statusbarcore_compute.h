// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Ported from uzdoom@da81b347eaa009b5a88a1aaf1d4b9406ffacc05f: src/common/statusbar/base_sbar.cpp, the status bar core's arithmetic.
#pragma once

#include <string>

namespace zx {
namespace sbarcore {

// [rc4l] UZDoom's DI_ draw flags, which a script status bar passes; SBARINFO's own DI_ flags in sbar.h are other values.
enum DrawFlags : int
{
	DI_SKIPICON = 0x1,
	DI_SKIPALTICON = 0x2,
	DI_SKIPSPAWN = 0x4,
	DI_SKIPREADY = 0x8,
	DI_ALTICONFIRST = 0x10,
	DI_TRANSLATABLE = 0x20,
	DI_FORCESCALE = 0x40,
	DI_DIM = 0x80,
	DI_DIMDEPLETED = 0x400,
	DI_DONTANIMATE = 0x800,
	DI_MIRROR = 0x1000,
	DI_ITEM_RELCENTER = 0x2000,
	DI_MIRRORY = 0x40000000,

	DI_SCREEN_MANUAL_ALIGN = 0x4000,
	DI_SCREEN_TOP = DI_SCREEN_MANUAL_ALIGN,
	DI_SCREEN_VCENTER = 0x8000 | DI_SCREEN_MANUAL_ALIGN,
	DI_SCREEN_BOTTOM = 0x10000 | DI_SCREEN_MANUAL_ALIGN,
	DI_SCREEN_VMASK = 0x18000 | DI_SCREEN_MANUAL_ALIGN,
	DI_SCREEN_LEFT = DI_SCREEN_MANUAL_ALIGN,
	DI_SCREEN_HCENTER = 0x20000 | DI_SCREEN_MANUAL_ALIGN,
	DI_SCREEN_RIGHT = 0x40000 | DI_SCREEN_MANUAL_ALIGN,
	DI_SCREEN_HMASK = 0x60000 | DI_SCREEN_MANUAL_ALIGN,

	DI_ITEM_TOP = 0x80000,
	DI_ITEM_VCENTER = 0x100000,
	DI_ITEM_BOTTOM = 0,
	DI_ITEM_VOFFSET = 0x180000,
	DI_ITEM_VMASK = 0x180000,
	DI_ITEM_LEFT = 0x200000,
	DI_ITEM_HCENTER = 0,
	DI_ITEM_RIGHT = 0x400000,
	DI_ITEM_HOFFSET = 0x600000,
	DI_ITEM_HMASK = 0x600000,

	DI_TEXT_ALIGN_RIGHT = 0x800000,
	DI_TEXT_ALIGN_CENTER = 0x1000000,
	DI_TEXT_ALIGN = 0x1800000,

	DI_ALPHAMAPPED = 0x2000000,
	DI_NOSHADOW = 0x4000000,
	DI_FORCEFILL = 0x20000000,
};

// [rc4l] FormatNumber's flags.
enum NumberFlags : int
{
	FNF_WHENNOTZERO = 0x1,
	FNF_FILLZEROS = 0x2,
};

// [rc4l] A HUD font's monospacing, as the script's EMonospacing numbers it.
enum Monospacing : int
{
	Mono_Off = 0,
	Mono_CellLeft = 1,
	Mono_CellCenter = 2,
	Mono_CellRight = 3,
};

// [rc4l] A number as text: empty for a zero when asked, clamped to maxsize digits, padded to minsize with spaces or zeros, after the prefix.
std::string ComputeFormatNumber(int number, int minsize, int maxsize, int flags, const std::string &prefix);

// [rc4l] A resolution of 0 means 320 wide or 200 high.
void ComputeValidResolution(int &hres, int &vres);

// [rc4l] The whole-number scale that fits the design size on the screen, the same both ways; the aspect inputs are ActiveRatio's.
void ComputeCleanFactors(int designW, int designH, int realW, int realH, bool tallerThanWide, int aspectMultiplier, int &cleanX, int &cleanY);

// [rc4l] Where a status bar of the design size sits on the screen and how much it scales.
struct BarScale
{
	int StX;
	int StY;
	int SBarTop;
	double ScaleX;
	double ScaleY;
};

// [rc4l] A status bar's placement at FUA's HUD scale of 1 with square pixels; 320x200 and 640x400 designs keep the 4:3 aspect they were drawn for.
BarScale ComputeBarScale(int screenW, int screenH, int hres, int vres, int relTop);

// [rc4l] Flags with the screen corner picked from the position's signs when the caller did not pick one.
int ComputeAutoAlign(int flags, double x, double y);

// [rc4l] An item's drawn size and offsets after fitting it in a box, where a box side of 0 or less is no limit.
struct ItemBox
{
	double W;
	double H;
	double Left;
	double Top;
};

ItemBox ComputeItemBox(double texW, double texH, double texLeft, double texTop, double boxW, double boxH, double scaleX, double scaleY, int flags);

// [rc4l] Moves a position from the item's anchor, which the flags pick, to its top left corner.
void ComputeItemAnchor(int flags, const ItemBox &box, double &x, double &y);

// [rc4l] A fullscreen HUD position to screen pixels: scaled, then counted from the corner or centre the flags pick.
void ComputeFullscreenPlace(int flags, int screenW, int screenH, double scaleX, double scaleY, double &x, double &y, double &w, double &h);

// [rc4l] A status bar position to screen pixels by the bar's placement.
void ComputeBarPlace(const BarScale &bar, double &x, double &y, double &w, double &h);

// [rc4l] A rectangle in whole pixels, its size taken from the far edge so fractions do not add up to an extra pixel.
struct PixelRect
{
	int X;
	int Y;
	int W;
	int H;
};

PixelRect ComputePixelRect(double x, double y, double w, double h);

// [rc4l] How far left a line of text moves for its alignment, given its width.
double ComputeTextAlignShift(int flags, double width);

// [rc4l] How far a glyph moves right inside a monospaced cell.
double ComputeCellShift(int monospacing, int spacing, double glyphW);

// [rc4l] Whether a mod's status bar class wins, as the last of it, the gameinfo status bar and the SBARINFO lump to be loaded does, and the class on a tie.
bool ComputeUseStatusBarClass(bool hasClass, int classFile, int statusbarFile, int sbarinfoFile);

// [rc4l] How far the pen moves after a glyph: a cell when monospaced, else the glyph's width and spacing less its left offset.
double ComputeGlyphAdvance(bool monospaced, int spacing, int width, double leftOffset, double scaleX);

} // namespace sbarcore
} // namespace zx
