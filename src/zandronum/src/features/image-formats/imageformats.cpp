// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] ANM pictures and Hexen's and Strife's startup screen lumps as textures, as UZDoom loads them (uzdoom@a8e7a7c9c9 anmtexture.cpp, startuptexture.cpp).

#include "doomtype.h"
#include "files.h"
#include "w_wad.h"
#include "v_palette.h"
#include "bitmap.h"
#include "colormatcher.h"
#include "textures/textures.h"
#include "features/image-formats/computation/anm_compute.h"
#include "features/image-formats/computation/startupimage_compute.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

using namespace zx::imageformats;

namespace {

// [Doruk-Aksoy] Fills a picture's row-major palette indices and, when it has its own palette, its RGB colours.
typedef void (*ImageDecoder)(const uint8_t *lump, size_t size, int width, int height, uint8_t *indices, uint8_t rgb[768]);

std::vector<uint8_t> ReadWholeLump(int lumpnum)
{
	FMemLump lump = Wads.ReadLump(lumpnum);
	const uint8_t *mem = (const uint8_t *)lump.GetMem();
	return std::vector<uint8_t>(mem, mem + Wads.LumpLength(lumpnum));
}

void DecodeAnm(const uint8_t *lump, size_t size, int, int, uint8_t *indices, uint8_t rgb[768])
{
	ComputeAnmFirstFrame(lump, size, indices, rgb);
}

void DecodeHexenPage(const uint8_t *lump, size_t, int width, int height, uint8_t *indices, uint8_t rgb[768])
{
	ComputeStartupPalette(lump, rgb);
	ComputePlanarToChunky(lump + 48, width, height, indices);
}

// [Doruk-Aksoy] A notch takes the STARTUP picture's palette from whichever namespace holds it, black without one, as UZDoom's notches do.
void DecodeNotch(const uint8_t *lump, size_t, int width, int height, uint8_t *indices, uint8_t rgb[768])
{
	const FTextureID id = TexMan.CheckForTexture("STARTUP", FTexture::TEX_Any);
	int page = id.isValid() ? TexMan[id]->GetSourceLump() : -1;
	if (page < 0) page = Wads.CheckNumForName("STARTUP");
	if (page >= 0 && (size_t)Wads.LumpLength(page) == ComputeStartupLump("STARTUP").size)
	{
		ComputeStartupPalette(ReadWholeLump(page).data(), rgb);
	}
	ComputeNotchIndices(lump, (size_t)width * height, indices);
}

void DecodeStrifeBackground(const uint8_t *lump, size_t size, int, int, uint8_t *indices, uint8_t *)
{
	ComputeStrifeStartupBackground(lump, size, indices);
}

void DecodeStrifePicture(const uint8_t *lump, size_t, int width, int height, uint8_t *indices, uint8_t *)
{
	memcpy(indices, lump, (size_t)width * height);
}

// [Doruk-Aksoy] A picture its decoder turns into palette indices: drawn paletted through the game palette, and in true colour through its own when it has one.
class FDecodedImageTexture : public FTexture
{
public:
	FDecodedImageTexture(int lumpnum, int width, int height, bool ownPalette, ImageDecoder decoder)
		: FTexture(NULL, lumpnum), OwnPalette(ownPalette), Decoder(decoder)
	{
		Width = width;
		Height = height;
		bMasked = !ownPalette;
		CalcBitSize();
	}

	~FDecodedImageTexture()
	{
		Unload();
		if (Spans != NULL) FreeSpans(Spans);
	}

	const BYTE *GetColumn(unsigned int column, const Span **spans_out)
	{
		if (Pixels == NULL) MakeTexture();
		if (column >= (unsigned)Width) column = WidthMask + 1 == Width ? column & WidthMask : column % Width;
		if (spans_out != NULL)
		{
			if (Spans == NULL) Spans = CreateSpans(Pixels);
			*spans_out = Spans[column];
		}
		return Pixels + column * Height;
	}

	const BYTE *GetPixels()
	{
		if (Pixels == NULL) MakeTexture();
		return Pixels;
	}

	void Unload()
	{
		delete[] Pixels;
		Pixels = NULL;
	}

	FTextureFormat GetFormat()
	{
		return OwnPalette ? TEX_RGB : TEX_Pal;
	}

	bool UseBasePalette()
	{
		return !OwnPalette;
	}

	int CopyTrueColorPixels(FBitmap *bmp, int x, int y, int rotate, FCopyInfo *inf)
	{
		if (!OwnPalette) return FTexture::CopyTrueColorPixels(bmp, x, y, rotate, inf);
		std::vector<uint8_t> indices;
		uint8_t rgb[768];
		Decode(indices, rgb);
		PalEntry pe[256];
		for (int i = 0; i < 256; i++) pe[i] = PalEntry(255, rgb[i * 3], rgb[i * 3 + 1], rgb[i * 3 + 2]);
		bmp->CopyPixelData(x, y, indices.data(), Width, Height, 1, Width, rotate, pe, inf);
		return 0;
	}

private:
	bool OwnPalette;
	ImageDecoder Decoder;
	BYTE *Pixels = NULL;
	Span **Spans = NULL;

	void Decode(std::vector<uint8_t> &indices, uint8_t rgb[768])
	{
		indices.assign((size_t)Width * Height, 0);
		memset(rgb, 0, 768);
		const std::vector<uint8_t> lump = ReadWholeLump(SourceLump);
		Decoder(lump.data(), lump.size(), Width, Height, indices.data(), rgb);
	}

	void MakeTexture()
	{
		std::vector<uint8_t> indices;
		uint8_t rgb[768];
		Decode(indices, rgb);
		BYTE remap[256];
		for (int i = 0; i < 256; i++) remap[i] = OwnPalette ? ColorMatcher.Pick(rgb[i * 3], rgb[i * 3 + 1], rgb[i * 3 + 2]) : GPalette.Remap[i];
		Pixels = new BYTE[Width * Height];
		for (int x = 0; x < Width; x++)
		{
			for (int y = 0; y < Height; y++) Pixels[x * Height + y] = remap[indices[(size_t)y * Width + x]];
		}
	}
};

} // namespace

FTexture *AnmTexture_TryCreate(FileReader &file, int lumpnum)
{
	char id[4];
	file.Seek(0, SEEK_SET);
	if (lumpnum < 0 || file.Read(id, 4) != 4 || memcmp(id, "LPF ", 4) != 0) return NULL;
	const std::vector<uint8_t> lump = ReadWholeLump(lumpnum);
	if (!ComputeIsAnm(lump.data(), lump.size())) return NULL;
	return new FDecodedImageTexture(lumpnum, kAnmWidth, kAnmHeight, true, DecodeAnm);
}

FTexture *StartupPageTexture_TryCreate(FileReader &file, int lumpnum)
{
	if (lumpnum < 0) return NULL;
	char name[9];
	Wads.GetLumpName(name, lumpnum);
	name[8] = 0;
	const StartupLump kind = ComputeStartupLump(name);
	if (kind.kind == StartupKind::None || (size_t)file.GetLength() != kind.size) return NULL;
	const std::vector<uint8_t> lump = ReadWholeLump(lumpnum);
	if (!ComputeLooksLikeRawPage(lump.data(), lump.size(), kind.size)) return NULL;
	static const ImageDecoder decoders[] = { NULL, DecodeHexenPage, DecodeNotch, DecodeStrifeBackground, DecodeStrifePicture };
	const bool own = kind.kind == StartupKind::HexenPage || kind.kind == StartupKind::Notch;
	return new FDecodedImageTexture(lumpnum, kind.width, kind.height, own, decoders[(int)kind.kind]);
}
