// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Folder and sheet fonts' glyph rules from UZDoom's font.cpp, mapped onto FUA's single-byte (Windows-1252) text.

#ifndef ZX_FONTGLYPH_COMPUTE_H
#define ZX_FONTGLYPH_COMPUTE_H

#include <map>
#include <string>
#include <vector>

namespace zx { namespace fontformats {

// [Doruk-Aksoy] The font folder a lump sits under, lower-cased (fonts/<key>/...), or empty when it is not in one.
std::string ComputeFontFolderKey(const char *lumpFullName);

// [Doruk-Aksoy] The code point a glyph file names, its base read as hexadecimal; -1 when the name is not one, a sheet also taking codes below '!'.
long long ComputeFolderGlyphCode(const char *lumpFullName, bool sheet);

// [Doruk-Aksoy] The Unicode code point FUA's text byte shows: itself, except 0x80-0x9F, which are Windows-1252's.
int ComputeByteCodepoint(int byte);

// [Doruk-Aksoy] The glyph each text byte draws, from glyphs keyed by code point (-1 where none); a sheet spanning 0x7F to 0xA0 first moves its 0x80-0x9F cells to their Windows-1252 code points, as UZDoom's map1252 does.
void ComputeByteGlyphs(const std::map<int, int> &glyphs, bool sheet, int minChar, int maxChar, int out[256]);

// [Doruk-Aksoy] One cell of a sheet: its code point and top left texel.
struct SheetCell
{
	int code, x, y;
};

// [Doruk-Aksoy] The cells of a `width` by `height` sheet cut into `cellWidth` by `cellHeight`, row by row from `firstCode`.
std::vector<SheetCell> ComputeSheetCells(int width, int height, int cellWidth, int cellHeight, int firstCode);

// [Doruk-Aksoy] How tall a glyph makes its font: its drawn height and top offset's size, rounded.
int ComputeGlyphFontHeight(double height, double topOffset);

// [Doruk-Aksoy] A folder font's space: font.inf's, else the caller's, else half the N's advance, else 4.
int ComputeFolderSpaceWidth(int infSpaceWidth, int spaceWidthArg, bool hasN, int nAdvance);

enum class FontSource { None, SingleLump, Picture, Folder };

// [Doruk-Aksoy] Which source V_GetFont builds a font from: a FON lump or a picture unless a folder comes from a later file, as uzdoom v_font.cpp decides it (comparing the picture's lump number with the folder's file number, as UZDoom does).
FontSource ComputeFontSource(bool fonLump, int lumpFile, bool picture, int pictureLump, bool folder, int folderFile);

}} // namespace zx::fontformats

#endif // ZX_FONTGLYPH_COMPUTE_H
