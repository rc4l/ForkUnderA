// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/font-formats/computation/fontglyph_compute.h"

#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace zx { namespace fontformats {

namespace {

// [Doruk-Aksoy] uzdoom utf8.cpp's win1252map: the code point each byte 0x80-0x9F stands for.
const int kWin1252[32] = {
	0x20AC, 0x81, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0x8D, 0x017D, 0x8F,
	0x90, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x9D, 0x017E, 0x0178,
};

} // namespace

std::string ComputeFontFolderKey(const char *lumpFullName)
{
	static const char kFonts[] = "fonts/";
	for (size_t i = 0; i < sizeof(kFonts) - 1; i++)
	{
		if (std::tolower((unsigned char)lumpFullName[i]) != kFonts[i]) return std::string();
	}
	const char *start = lumpFullName + sizeof(kFonts) - 1;
	const char *slash = std::strchr(start, '/');
	if (slash == nullptr || slash == start) return std::string();
	std::string key(start, slash);
	for (char &c : key) c = (char)std::tolower((unsigned char)c);
	return key;
}

long long ComputeFolderGlyphCode(const char *lumpFullName, bool sheet)
{
	// [Doruk-Aksoy] The base is the name past its last slash without its last extension, as ExtractFileBase gives it.
	const char *slash = std::strrchr(lumpFullName, '/');
	std::string base = slash != nullptr ? slash + 1 : lumpFullName;
	const size_t dot = base.rfind('.');
	if (dot != std::string::npos) base.erase(dot);
	char *endp;
	const long long position = std::strtoll(base.c_str(), &endp, 16);
	const long long low = sheet ? 0 : '!';
	if (*endp == 0 || (*endp == '.' && position >= low && position < 0xffff)) return position;
	return -1;
}

int ComputeByteCodepoint(int byte)
{
	return byte >= 0x80 && byte < 0xA0 ? kWin1252[byte - 0x80] : byte;
}

void ComputeByteGlyphs(const std::map<int, int> &glyphs, bool sheet, int minChar, int maxChar, int out[256])
{
	std::map<int, int> placed = glyphs;
	if (sheet && minChar < 0x80 && maxChar >= 0xA0)
	{
		for (int i = 0x80; i < 0xA0; i++)
		{
			const int target = kWin1252[i - 0x80];
			auto from = placed.find(i);
			if (target != i && from != placed.end() && placed.count(target) == 0)
			{
				placed[target] = from->second;
				placed.erase(from);
			}
		}
	}
	for (int b = 0; b < 256; b++)
	{
		auto it = placed.find(ComputeByteCodepoint(b));
		out[b] = it != placed.end() ? it->second : -1;
	}
}

std::vector<SheetCell> ComputeSheetCells(int width, int height, int cellWidth, int cellHeight, int firstCode)
{
	std::vector<SheetCell> cells;
	// [Doruk-Aksoy] UZDoom divides by a zero cell size; here such a sheet has no cells.
	if (cellWidth <= 0 || cellHeight <= 0) return cells;
	const int across = width / cellWidth, down = height / cellHeight;
	for (int y = 0; y < down; y++)
	{
		for (int x = 0; x < across; x++)
		{
			cells.push_back(SheetCell{ firstCode + x + y * across, x * cellWidth, y * cellHeight });
		}
	}
	return cells;
}

int ComputeGlyphFontHeight(double height, double topOffset)
{
	return int(height + std::fabs(topOffset) + 0.5);
}

int ComputeFolderSpaceWidth(int infSpaceWidth, int spaceWidthArg, bool hasN, int nAdvance)
{
	if (infSpaceWidth != 0) return infSpaceWidth;
	if (spaceWidthArg != -1) return spaceWidthArg;
	return hasN ? (nAdvance + 1) / 2 : 4;
}

FontSource ComputeFontSource(bool fonLump, int lumpFile, bool picture, int pictureLump, bool folder, int folderFile)
{
	if (fonLump && lumpFile >= folderFile) return FontSource::SingleLump;
	if (picture && (!folder || pictureLump >= folderFile)) return FontSource::Picture;
	return folder ? FontSource::Folder : FontSource::None;
}

}} // namespace zx::fontformats
