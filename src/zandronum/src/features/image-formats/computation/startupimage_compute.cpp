// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/image-formats/computation/startupimage_compute.h"

#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace zx { namespace imageformats {

namespace {

struct NamedLump
{
	const char *name;
	StartupLump lump;
};

// [Doruk-Aksoy] UZDoom's StartupPageImage_TryCreate names, sizes and kinds.
const NamedLump kStartupLumps[] = {
	{ "STARTUP",  { StartupKind::HexenPage, 640, 480, 48 + 640 * 480 / 2 } },
	{ "NOTCH",    { StartupKind::Notch, 16, 23, 16 * 23 / 2 } },
	{ "NETNOTCH", { StartupKind::Notch, 4, 16, 4 * 16 / 2 } },
	{ "STARTUP0", { StartupKind::StrifeBackground, 320, 200, 64000 } },
	{ "STRTPA1",  { StartupKind::StrifePicture, 32, 64, 32 * 64 } },
	{ "STRTPB1",  { StartupKind::StrifePicture, 32, 64, 32 * 64 } },
	{ "STRTPC1",  { StartupKind::StrifePicture, 32, 64, 32 * 64 } },
	{ "STRTPD1",  { StartupKind::StrifePicture, 32, 64, 32 * 64 } },
	{ "STRTLZ1",  { StartupKind::StrifePicture, 16, 16, 16 * 16 } },
	{ "STRTLZ2",  { StartupKind::StrifePicture, 16, 16, 16 * 16 } },
	{ "STRTBOT",  { StartupKind::StrifePicture, 48, 48, 48 * 48 } },
};

// [Doruk-Aksoy] A lump name compared as UZDoom's CheckFileName does: its first eight characters, case ignored.
bool SameLumpName(const char *a, const char *b)
{
	for (int i = 0; i < 8; i++)
	{
		if (toupper((unsigned char)a[i]) != toupper((unsigned char)b[i])) return false;
		if (a[i] == 0) return true;
	}
	return true;
}

int Short(const uint8_t *p)
{
	return int16_t(uint16_t(p[0] | (p[1] << 8)));
}

uint32_t Long(const uint8_t *p)
{
	return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}

} // namespace

StartupLump ComputeStartupLump(const char *name)
{
	for (const NamedLump &entry : kStartupLumps)
	{
		if (SameLumpName(name, entry.name)) return entry.lump;
	}
	return { StartupKind::None, 0, 0, 0 };
}

bool ComputeLooksLikeRawPage(const uint8_t *data, size_t size, size_t wanted)
{
	if (size != wanted) return false;
	if (size < 8) return true;
	const int height = Short(data + 2);
	const int width = Short(data);
	if (height <= 0 || height >= 510 || width <= 0 || width >= 15997) return true;
	// [Doruk-Aksoy] UZDoom's column walk ends in "raw" for any column not starting right after the directory, so only all of them starting there makes a patch.
	if (size_t(width) * 4 + 8 > size) return true;
	for (int x = 0; x < width; ++x)
	{
		if (Long(data + 8 + x * 4) != uint32_t(width) * 4 + 8) return true;
	}
	return false;
}

void ComputeStartupPalette(const uint8_t *lump, uint8_t rgb[16 * 3])
{
	for (int i = 0; i < 16 * 3; i++)
	{
		const uint8_t c = lump[i];
		rgb[i] = uint8_t((c << 2) | ((c >> 4) & 0x03));
	}
}

void ComputePlanarToChunky(const uint8_t *planes, int width, int height, uint8_t *indices)
{
	const size_t plane = size_t(width / 8) * size_t(height);
	const uint8_t *p1 = planes, *p2 = p1 + plane, *p3 = p2 + plane, *p4 = p3 + plane;
	for (size_t at = 0; at < plane; at++)
	{
		for (int bit = 0; bit < 8; bit++)
		{
			const int mask = 0x80 >> bit;
			*indices++ = uint8_t(((p4[at] & mask) ? 8 : 0) | ((p3[at] & mask) ? 4 : 0) | ((p2[at] & mask) ? 2 : 0) | ((p1[at] & mask) ? 1 : 0));
		}
	}
}

void ComputeNotchIndices(const uint8_t *lump, size_t pixels, uint8_t *indices)
{
	for (size_t i = 0; i < pixels / 2; i++)
	{
		indices[i * 2] = lump[i] >> 4;
		indices[i * 2 + 1] = lump[i] & 15;
	}
}

void ComputeStrifeStartupBackground(const uint8_t *lump, size_t size, uint8_t page[320 * 200])
{
	memset(page, 0xF0, 320 * 200);
	const size_t from = 57 * 320, rows = 95 * 320;
	if (size <= from) return;
	const size_t have = size - from < rows ? size - from : rows;
	memcpy(page + 41 * 320, lump + from, have);
}

}} // namespace zx::imageformats
