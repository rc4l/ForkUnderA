// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/font-formats/computation/hexfont_compute.h"

#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

namespace zx { namespace fontformats {

namespace {

const int kRows = 16;

int HexDigit(char c)
{
	if (c >= '0' && c <= '9') return c - '0';
	return (std::tolower((unsigned char)c) - 'a' + 10) & 15;
}

int BytesPerRow(const std::vector<uint8_t> &rows)
{
	return (int)rows.size() / kRows;
}

bool Set(const std::vector<uint8_t> &rows, int perRow, int x, int y)
{
	return (rows[y * perRow + x / 8] & (128 >> (x % 8))) != 0;
}

} // namespace

std::map<int, std::vector<uint8_t>> ComputeParseHexFont(const char *text, size_t length)
{
	std::map<int, std::vector<uint8_t>> glyphs;
	const std::string all(text, length);
	size_t at = 0;
	while (at < all.size())
	{
		size_t eol = all.find('\n', at);
		if (eol == std::string::npos) eol = all.size();
		const std::string line = all.substr(at, eol - at);
		at = eol + 1;
		const size_t colon = line.find(':');
		if (colon == std::string::npos) continue;
		const unsigned long long code = std::strtoull(line.substr(0, colon).c_str(), nullptr, 16);
		std::string data;
		for (size_t i = colon + 1; i < line.size(); i++)
		{
			if (std::isxdigit((unsigned char)line[i])) data += line[i];
		}
		if (code >= 65536 || data == std::string(32, '0')) continue;
		std::vector<uint8_t> bytes;
		for (size_t i = 0; i + 1 < data.size(); i += 2) bytes.push_back((uint8_t)(HexDigit(data[i]) * 16 + HexDigit(data[i + 1])));
		glyphs[(int)code] = bytes;
	}
	return glyphs;
}

HexGlyph ComputeHexConsoleGlyph(const std::vector<uint8_t> &rows)
{
	const int perRow = BytesPerRow(rows);
	HexGlyph g{ perRow * 9, kRows, std::vector<uint8_t>(size_t(perRow * 9 * kRows), 0) };
	for (int y = 0; y < kRows; y++)
	{
		for (int x = 0; x < perRow * 8; x++)
		{
			if (!Set(rows, perRow, x, y)) continue;
			g.indices[size_t(y * g.width + x)] = (uint8_t)(y + 2);
			// [Doruk-Aksoy] The shadow is written before the next row's glyph, which covers it where they meet.
			if (y != kRows - 1) g.indices[size_t((y + 1) * g.width + x + 1)] = 1;
		}
	}
	return g;
}

HexGlyph ComputeHexSmallGlyph(const std::vector<uint8_t> &rows)
{
	const int perRow = BytesPerRow(rows);
	HexGlyph g{ 2 + perRow * 8, kRows + 2, std::vector<uint8_t>(size_t((2 + perRow * 8) * (kRows + 2)), 0) };
	auto layer = [&](int ox, int oy, uint8_t color) {
		for (int y = 0; y < kRows; y++)
		{
			for (int x = 0; x < perRow * 8; x++)
			{
				if (Set(rows, perRow, x, y)) g.indices[size_t((oy + y) * g.width + ox + x)] = color;
			}
		}
	};
	for (int ox = 0; ox < 3; ox++)
	{
		for (int oy = 0; oy < 3; oy++)
		{
			if (ox != 1 || oy != 1) layer(ox, oy, 1);
		}
	}
	layer(1, 1, 14);
	return g;
}

void ComputeHexConsoleGreys(uint8_t greys[18])
{
	greys[0] = 0;
	for (int i = 1; i < 18; i++)
	{
		const double lum = i == 1 ? 0.01 : 0.5 + (i - 2) * (0.5 / 17.);
		greys[i] = (uint8_t)(lum * 255);
	}
}

void ComputeHexSmallGreys(uint8_t greys[18])
{
	for (int i = 0; i < 18; i++) greys[i] = (uint8_t)(i * 255 / 17);
}

int ComputeHexAdvance(const std::vector<uint8_t> &rows)
{
	return BytesPerRow(rows) * 9;
}

}} // namespace zx::fontformats
