// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Hexen's and Strife's startup screen lumps as pictures, the way UZDoom's startuptexture.cpp reads them (uzdoom@a8e7a7c9c9).

#ifndef ZX_STARTUPIMAGE_COMPUTE_H
#define ZX_STARTUPIMAGE_COMPUTE_H

#include <cstddef>
#include <cstdint>

namespace zx { namespace imageformats {

enum class StartupKind
{
	None,
	HexenPage,         // STARTUP: a 16-colour palette, then 640x480 in four bit planes
	Notch,             // NOTCH and NETNOTCH: two pixels a byte in STARTUP's palette
	StrifeBackground,  // STARTUP0: the game palette, 95 of its rows shown as Strife does
	StrifePicture,     // STRTPA1 and the rest: plain game-palette pixels
};

struct StartupLump
{
	StartupKind kind;
	int width, height;
	size_t size;       // the only lump length the kind takes
};

// [Doruk-Aksoy] What a lump of this eight-character name is as a startup picture, from UZDoom's table; kind None when the name is none of them.
StartupLump ComputeStartupLump(const char *name);

// [Doruk-Aksoy] Whether a lump of exactly `wanted` bytes is a raw picture and not a Doom patch, UZDoom's CheckIfRaw.
bool ComputeLooksLikeRawPage(const uint8_t *data, size_t size, size_t wanted);

// [Doruk-Aksoy] STARTUP's first 48 bytes, sixteen 6-bit RGB entries, as 8-bit components.
void ComputeStartupPalette(const uint8_t *lump, uint8_t rgb[16 * 3]);

// [Doruk-Aksoy] A 4-bit planar picture (four planes of width/8 bytes a row) as one palette index a pixel, row-major.
void ComputePlanarToChunky(const uint8_t *planes, int width, int height, uint8_t *indices);

// [Doruk-Aksoy] A notch's pixels, the high nibble of each byte first.
void ComputeNotchIndices(const uint8_t *lump, size_t pixels, uint8_t *indices);

// [Doruk-Aksoy] STARTUP0 as Strife draws it: colour 0xF0 with the lump's 95 rows from row 57 put at row 41 of a 320x200 page.
void ComputeStrifeStartupBackground(const uint8_t *lump, size_t size, uint8_t page[320 * 200]);

}} // namespace zx::imageformats

#endif // ZX_STARTUPIMAGE_COMPUTE_H
