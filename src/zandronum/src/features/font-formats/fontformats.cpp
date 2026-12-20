// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Folder, sheet and hex fonts as UZDoom builds them (uzdoom font.cpp FFont::FFont and ReadSheetFont, hexfont.cpp), each glyph put at the text byte that shows its code point.

#include <algorithm>
#include <cctype>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "doomtype.h"
#include "cmdlib.h"
#include "m_fixed.h"
#include "i_system.h"
#include "v_font.h"
#include "v_video.h"
#include "w_wad.h"
#include "textures/textures.h"
#include "textures/bitmap.h"
#include "features/font-formats/fontformats.h"
#include "features/font-formats/computation/fontglyph_compute.h"
#include "features/font-formats/computation/fontinf_compute.h"
#include "features/font-formats/computation/hexfont_compute.h"

namespace zx { namespace fontformats {

namespace {

// [Doruk-Aksoy] A glyph whose BGRA pixels were made here: a sheet's cell or a hex glyph, owned by the texture manager.
class FGlyphTexture : public FTexture
{
public:
	FGlyphTexture(int width, int height, std::vector<uint8_t> &&bgra) : FTexture(NULL, -1), Bgra(std::move(bgra))
	{
		Width = width;
		Height = height;
		UseType = TEX_FontChar;
		CalcBitSize();
	}

	~FGlyphTexture()
	{
		Unload();
		if (Spans != NULL) FreeSpans(Spans);
	}

	const BYTE *GetColumn(unsigned int column, const Span **spans_out)
	{
		if (Pixels == NULL) MakeTexture();
		if (column >= (unsigned)Width) column %= Width;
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

	FTextureFormat GetFormat() { return TEX_RGB; }
	bool UseBasePalette() { return false; }

	int CopyTrueColorPixels(FBitmap *bmp, int x, int y, int rotate, FCopyInfo *inf)
	{
		bmp->CopyPixelDataRGB(x, y, Bgra.data(), Width, Height, 4, Width * 4, rotate, CF_BGRA, inf);
		return -1;
	}

private:
	std::vector<uint8_t> Bgra;
	BYTE *Pixels = NULL;
	Span **Spans = NULL;

	// [Doruk-Aksoy] The paletted copy, column by column, as a truecolor PNG makes its own.
	void MakeTexture()
	{
		Pixels = new BYTE[Width * Height];
		for (int x = 0; x < Width; x++)
		{
			for (int y = 0; y < Height; y++)
			{
				const uint8_t *p = &Bgra[size_t(y * Width + x) * 4];
				Pixels[x * Height + y] = p[3] < 128 ? 0 : RGB32k.RGB[p[2] >> 3][p[1] >> 3][p[0] >> 3];
			}
		}
	}
};

FTexture *AddGlyph(int width, int height, std::vector<uint8_t> &&bgra, double scaleX, double scaleY)
{
	FTexture *tex = new FGlyphTexture(width, height, std::move(bgra));
	tex->xScale = FLOAT2FIXED(scaleX);
	tex->yScale = FLOAT2FIXED(scaleY);
	TexMan.AddTexture(tex);
	return tex;
}

std::string ReadText(int lump)
{
	FMemLump data = Wads.ReadLump(lump);
	return std::string((const char *)data.GetMem(), Wads.LumpLength(lump));
}

// [Doruk-Aksoy] The FFont FUA's v_font.cpp builds from its parts; these fonts fill its glyph table themselves.
class FFormatFont : public FFont
{
public:
	FFormatFont(const char *name, int lump) : FFont(lump)
	{
		Name = copystring(name);
		Next = FirstFont;
		FirstFont = this;
	}

	// [Doruk-Aksoy] Glyphs `byteGlyph` picks from `pics`, in one table from the first byte with a glyph to the last; false when none has one.
	bool Fill(const std::vector<FTexture *> &pics, const int byteGlyph[256])
	{
		int first = -1, last = -1;
		for (int b = 0; b < 256; b++)
		{
			if (byteGlyph[b] < 0) continue;
			if (first < 0) first = b;
			last = b;
		}
		if (first < 0) return false;
		FirstChar = first;
		LastChar = last;
		const int count = last - first + 1;
		Chars = new CharData[count];
		std::vector<FTexture *> charlumps(count, NULL);
		for (int i = 0; i < count; i++)
		{
			if (byteGlyph[first + i] >= 0) charlumps[i] = pics[byteGlyph[first + i]];
		}
		MakeGlyphs(charlumps.data(), count);
		return true;
	}

	void SetMetrics(int spaceWidth, int fontHeight, int kerning, int translationType)
	{
		SpaceWidth = spaceWidth;
		FontHeight = fontHeight;
		GlobalKerning = kerning;
		TranslationType = translationType;
	}

	void SetLuminosity(int minLum, int maxLum)
	{
		if (minLum >= 0) MinLum = minLum;
		if (maxLum >= 0) MaxLum = maxLum;
	}

	CharData &Glyph(int b) { return Chars[b - FirstChar]; }
	int First() const { return FirstChar; }
	int Last() const { return LastChar; }
	void FixMoves() { FixXMoves(); }
};

// [Doruk-Aksoy] A folder of one picture a glyph, named by its code point (UZDoom's Folder type without CellSize).
FFont *GlyphFolderFont(const char *name, const std::vector<int> &entries, const FontInf &inf)
{
	std::vector<FTexture *> pics;
	std::map<int, int> byCode;
	int fontHeight = 0;
	for (int lump : entries)
	{
		const char *full = Wads.GetLumpFullName(lump);
		const long long code = ComputeFolderGlyphCode(full, false);
		if (code < 0) continue;
		const FTextureID texid = TexMan.CheckForTexture(full, FTexture::TEX_MiscPatch);
		if (!texid.isValid()) continue;
		FTexture *pic = TexMan[texid];
		pic->xScale = FLOAT2FIXED(inf.scaleX);
		pic->yScale = FLOAT2FIXED(inf.scaleY);
		const int height = ComputeGlyphFontHeight(pic->GetScaledHeightDouble(), pic->GetScaledTopOffsetDouble());
		if (height > fontHeight) fontHeight = height;
		byCode[(int)code] = (int)pics.size();
		pics.push_back(pic);
	}
	int byteGlyph[256];
	ComputeByteGlyphs(byCode, false, 0, 0, byteGlyph);
	FFormatFont *font = new FFormatFont(name, entries[0]);
	if (!font->Fill(pics, byteGlyph))
	{
		delete font;
		return NULL;
	}
	for (int b = font->First(); b <= font->Last(); b++)
	{
		if (byteGlyph[b] >= 0) font->Glyph(b).XMove = (int)pics[byteGlyph[b]]->GetScaledWidthDouble();
	}
	const bool hasN = 'N' >= font->First() && 'N' <= font->Last() && font->Glyph('N').Pic != NULL;
	const int space = ComputeFolderSpaceWidth(inf.spaceWidth, -1, hasN, hasN ? font->Glyph('N').XMove : 0);
	font->SetMetrics(space, inf.fontHeight != 0 ? inf.fontHeight : fontHeight, inf.kerning, inf.translationType);
	font->SetLuminosity(inf.minLum, inf.maxLum);
	font->FixMoves();
	return font;
}

// [Doruk-Aksoy] Pictures cut into cells from their code point on, every cell a glyph (UZDoom's ReadSheetFont).
FFont *SheetFont(const char *name, const std::vector<int> &entries, const FontInf &inf)
{
	const int cellWidth = inf.cellWidth, cellHeight = inf.fontHeight;
	std::vector<FTexture *> pics;
	std::map<int, int> byCode;
	int minChar = INT_MAX, maxChar = INT_MIN;
	for (int lump : entries)
	{
		const char *full = Wads.GetLumpFullName(lump);
		const long long code = ComputeFolderGlyphCode(full, true);
		if (code < 0) continue;
		const FTextureID texid = TexMan.CheckForTexture(full, FTexture::TEX_MiscPatch);
		if (!texid.isValid()) continue;
		FTexture *sheet = TexMan[texid];
		FBitmap bmp;
		if (!bmp.Create(sheet->GetWidth(), sheet->GetHeight())) continue;
		sheet->CopyTrueColorPixels(&bmp, 0, 0);
		const std::vector<SheetCell> cells = ComputeSheetCells(sheet->GetWidth(), sheet->GetHeight(), cellWidth, cellHeight, (int)code);
		if ((int)code < minChar) minChar = (int)code;
		for (const SheetCell &cell : cells)
		{
			std::vector<uint8_t> bgra(size_t(cellWidth * cellHeight) * 4);
			for (int y = 0; y < cellHeight; y++)
			{
				memcpy(&bgra[size_t(y * cellWidth) * 4], bmp.GetPixels() + ((cell.y + y) * bmp.GetPitch() + cell.x * 4), size_t(cellWidth) * 4);
			}
			byCode[cell.code] = (int)pics.size();
			pics.push_back(AddGlyph(cellWidth, cellHeight, std::move(bgra), inf.scaleX, inf.scaleY));
			if (cell.code > maxChar) maxChar = cell.code;
		}
	}
	int byteGlyph[256];
	ComputeByteGlyphs(byCode, true, minChar, maxChar, byteGlyph);
	FFormatFont *font = new FFormatFont(name, entries[0]);
	if (!font->Fill(pics, byteGlyph))
	{
		delete font;
		return NULL;
	}
	for (int b = font->First(); b <= font->Last(); b++) font->Glyph(b).XMove = int(cellWidth / inf.scaleX);
	font->SetMetrics(cellWidth, cellHeight, inf.kerning, inf.translationType);
	font->SetLuminosity(inf.minLum, inf.maxLum);
	return font;
}

// [Doruk-Aksoy] One of UZDoom's two hex fonts: each byte's glyph drawn in greys, a missing one advancing 9.
void HexFont(const char *name, int lump, const std::map<int, std::vector<uint8_t>> &glyphs, bool console)
{
	uint8_t greys[18];
	if (console) ComputeHexConsoleGreys(greys);
	else ComputeHexSmallGreys(greys);
	std::vector<FTexture *> pics;
	int byteGlyph[256];
	for (int b = 0; b < 256; b++)
	{
		byteGlyph[b] = -1;
		auto it = glyphs.find(ComputeByteCodepoint(b));
		if (it == glyphs.end()) continue;
		const HexGlyph g = console ? ComputeHexConsoleGlyph(it->second) : ComputeHexSmallGlyph(it->second);
		std::vector<uint8_t> bgra(size_t(g.width * g.height) * 4, 0);
		for (size_t i = 0; i < g.indices.size(); i++)
		{
			if (g.indices[i] == 0) continue;
			const uint8_t grey = greys[g.indices[i]];
			bgra[i * 4] = bgra[i * 4 + 1] = bgra[i * 4 + 2] = grey;
			bgra[i * 4 + 3] = 255;
		}
		byteGlyph[b] = (int)pics.size();
		pics.push_back(AddGlyph(g.width, g.height, std::move(bgra), 1, 1));
	}
	FFormatFont *font = new FFormatFont(name, lump);
	if (!font->Fill(pics, byteGlyph))
	{
		delete font;
		return;
	}
	for (int b = font->First(); b <= font->Last(); b++)
	{
		auto it = glyphs.find(ComputeByteCodepoint(b));
		font->Glyph(b).XMove = it != glyphs.end() ? ComputeHexAdvance(it->second) : 9;
	}
	// [Doruk-Aksoy] UZDoom tints the console font with the console's colour ramps and the small one with the standard ones.
	font->SetMetrics(9, console ? 16 : 18, console ? 0 : -1, console ? 1 : 0);
	font->SetLuminosity(greys[1], greys[17]);
	font->LoadTranslations();
}

} // namespace

namespace {

// [Doruk-Aksoy] The lumps under each fonts/<key>/ folder, made once a file set so a font missing everywhere costs no scan of every lump.
std::map<std::string, std::vector<int>> g_folders;
bool g_indexed = false;

} // namespace

void IndexFontFolders()
{
	g_folders.clear();
	const int lumps = Wads.GetNumLumps();
	for (int i = 0; i < lumps; i++)
	{
		const std::string key = ComputeFontFolderKey(Wads.GetLumpFullName(i));
		if (!key.empty()) g_folders[key].push_back(i);
	}
	g_indexed = true;
}

int FindFontFolder(const char *name, std::vector<int> &entries)
{
	if (!g_indexed) IndexFontFolders();
	entries.clear();
	int file = -1;
	auto folder = g_folders.find(ComputeFontFolderKey((std::string("fonts/") + name + "/").c_str()));
	if (folder == g_folders.end()) return file;
	for (int i : folder->second)
	{
		if (Wads.CheckNumForFullName(Wads.GetLumpFullName(i)) != i) continue;
		const int owner = Wads.GetLumpFile(i);
		// [Doruk-Aksoy] A folder is one file's whole, so a later file's replaces an earlier one's entirely.
		if (owner > file)
		{
			file = owner;
			entries.clear();
		}
		if (owner == file) entries.push_back(i);
	}
	std::sort(entries.begin(), entries.end(), [](int a, int b) { return strcmp(Wads.GetLumpFullName(a), Wads.GetLumpFullName(b)) < 0; });
	return file;
}

FFont *CreateFolderFont(const char *name, const std::vector<int> &entries)
{
	FontInf inf;
	const std::string infName = std::string("fonts/") + name + "/font.inf";
	for (int lump : entries)
	{
		if (stricmp(Wads.GetLumpFullName(lump), infName.c_str()) != 0) continue;
		const std::string text = ReadText(lump);
		std::string error;
		if (!ComputeParseFontInf(text.data(), text.size(), inf, error)) I_Error("%s: %s", infName.c_str(), error.c_str());
	}
	FFont *font = inf.cellWidth > 0 ? SheetFont(name, entries, inf) : GlyphFolderFont(name, entries, inf);
	if (font != NULL) font->LoadTranslations();
	return font;
}

void CreateHexFonts()
{
	const int lump = Wads.CheckNumForFullName("newconsolefont.hex", 0);
	if (lump < 0) return;
	const std::string text = ReadText(lump);
	const std::map<int, std::vector<uint8_t>> glyphs = ComputeParseHexFont(text.data(), text.size());
	HexFont("NewConsoleFont", lump, glyphs, true);
	HexFont("NewSmallFont", lump, glyphs, false);
}

}} // namespace zx::fontformats
