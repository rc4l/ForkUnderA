// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Unifont .hex glyphs and UZDoom's two ways of drawing them (uzdoom hexfont.cpp): NewConsoleFont's shaded rows with a shadow, NewSmallFont's outline.

#ifndef ZX_HEXFONT_COMPUTE_H
#define ZX_HEXFONT_COMPUTE_H

#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

namespace zx { namespace fontformats {

// [Doruk-Aksoy] Each code point's bitmap rows (16 rows of 1 or 2 bytes), from `code:hex` lines; all-zero 8-wide glyphs and codes past 0xFFFF are left out.
std::map<int, std::vector<uint8_t>> ComputeParseHexFont(const char *text, size_t length);

// [Doruk-Aksoy] A glyph drawn as palette indices, row by row (index 0 transparent).
struct HexGlyph
{
	int width, height;
	std::vector<uint8_t> indices;
};

// [Doruk-Aksoy] NewConsoleFont's glyph: 9 texels a byte across, 16 down, row y at index y + 2, with an index 1 shadow down and to the right.
HexGlyph ComputeHexConsoleGlyph(const std::vector<uint8_t> &rows);

// [Doruk-Aksoy] NewSmallFont's glyph: 2 + 8 a byte across, 18 down, an index 1 outline round the index 14 glyph.
HexGlyph ComputeHexSmallGlyph(const std::vector<uint8_t> &rows);

// [Doruk-Aksoy] The grey each index draws in (0 unused): the console's 1 nearly black then 0.5 to 1 brightness, the small font's i * 255 / 17.
void ComputeHexConsoleGreys(uint8_t greys[18]);
void ComputeHexSmallGreys(uint8_t greys[18]);

// [Doruk-Aksoy] How far a glyph moves the pen: 9 texels a byte of its row.
int ComputeHexAdvance(const std::vector<uint8_t> &rows);

}} // namespace zx::fontformats

#endif // ZX_HEXFONT_COMPUTE_H
