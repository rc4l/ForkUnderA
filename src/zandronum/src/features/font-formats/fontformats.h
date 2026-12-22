// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] UZDoom's folder fonts (fonts/<name>/, sheets among them) and its two .hex fonts, for FUA's single-byte text.

#ifndef ZX_FONTFORMATS_H
#define ZX_FONTFORMATS_H

#include <vector>

class FFont;

namespace zx { namespace fontformats {

// [Doruk-Aksoy] Lists the lumps under fonts/, which V_InitFonts does for each file set before any font is looked up.
void IndexFontFolders();

// [Doruk-Aksoy] The lumps of fonts/<name>/ from the last file holding that folder, sorted by name, and that file; -1 when no file has it.
int FindFontFolder(const char *name, std::vector<int> &entries);

// [Doruk-Aksoy] A font from a folder's glyphs, a sheet font when its font.inf gives CellSize; NULL when it has no glyph FUA's text can show.
FFont *CreateFolderFont(const char *name, const std::vector<int> &entries);

// [Doruk-Aksoy] NewConsoleFont and NewSmallFont from the engine pk3's newconsolefont.hex, when it has one.
void CreateHexFonts();

}} // namespace zx::fontformats

#endif // ZX_FONTFORMATS_H
