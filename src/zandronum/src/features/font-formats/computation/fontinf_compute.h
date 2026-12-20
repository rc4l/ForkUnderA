// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] A folder font's font.inf, read as UZDoom's FFont constructor reads it (uzdoom font.cpp).

#ifndef ZX_FONTINF_COMPUTE_H
#define ZX_FONTINF_COMPUTE_H

#include <cstddef>
#include <string>

namespace zx { namespace fontformats {

// [Doruk-Aksoy] What font.inf sets; 0 or -1 where it is silent, as UZDoom's members start.
struct FontInf
{
	int kerning = 0;
	std::string altFont;
	double scaleX = 1, scaleY = 1;
	int spaceWidth = 0;
	int fontHeight = 0;
	int cellWidth = 0;		// [Doruk-Aksoy] CellSize's width, which makes the folder a sheet font
	int minLum = -1, maxLum = -1;
	int translationType = 0;	// [Doruk-Aksoy] 0 standard, 1 console
	bool lowercaseLatinOnly = false;
};

// [Doruk-Aksoy] Reads `text` into `out`; false with `error` set on what UZDoom's scanner stops at, such as a value missing or an unknown translation type.
bool ComputeParseFontInf(const char *text, size_t length, FontInf &out, std::string &error);

}} // namespace zx::fontformats

#endif // ZX_FONTINF_COMPUTE_H
