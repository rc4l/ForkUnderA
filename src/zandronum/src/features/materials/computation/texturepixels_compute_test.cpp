// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/materials/computation/texturepixels_compute.h"
#include "computation/bestcolor_compute.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <utility>
#include <vector>

using namespace zx::materials;

namespace {

// [rc4l] An RGBA picture `w` by `h`, all texels clear black.
std::vector<unsigned char> Clear(int w, int h) { return std::vector<unsigned char>(w * h * 4, 0); }

void Set(std::vector<unsigned char> &p, int w, int x, int y, unsigned char r, unsigned char g, unsigned char b, unsigned char a)
{
	unsigned char *t = &p[(y * w + x) * 4];
	t[0] = r; t[1] = g; t[2] = b; t[3] = a;
}

} // namespace

TEST(TexturePixels, NoTexelsAverageWhite)
{
	EXPECT_EQ(0xFFFFFFFFu, ComputeAverageColor(NULL, 0, false, 0));
}

TEST(TexturePixels, TheAverageIsEachChannelsMean)
{
	auto p = Clear(2, 1);
	Set(p, 2, 0, 0, 100, 20, 0, 255);
	Set(p, 2, 1, 0, 50, 40, 10, 255);
	EXPECT_EQ(0xFF4B1E05u, ComputeAverageColor(p.data(), 2, false, 0));
	// [rc4l] Scaling only applies when asked.
	EXPECT_EQ(0xFF4B1E05u, ComputeAverageColor(p.data(), 2, false, 255));
}

// [rc4l] A glow's colour is stretched so its brightest channel reaches the limit, keeping the others in proportion.
TEST(TexturePixels, ScalingTakesTheBrightestChannelToTheLimit)
{
	auto p = Clear(1, 1);
	Set(p, 1, 0, 0, 100, 50, 25, 255);
	EXPECT_EQ(0xFF994C26u, ComputeAverageColor(p.data(), 1, true, 153));
	// [rc4l] A black picture has no brightest channel to scale.
	auto black = Clear(1, 1);
	EXPECT_EQ(0xFF000000u, ComputeAverageColor(black.data(), 1, true, 153));
}

TEST(TexturePixels, KnownTransparencyIsKept)
{
	auto p = Clear(1, 1);
	EXPECT_EQ(1, ComputeTransparency(p.data(), 1, 1));
	EXPECT_EQ(0, ComputeTransparency(p.data(), 1, 0));
}

TEST(TexturePixels, OnlyPartialAlphaIsTransparent)
{
	auto p = Clear(3, 1);
	Set(p, 3, 1, 0, 0, 0, 0, 255);
	EXPECT_EQ(0, ComputeTransparency(p.data(), 3, -1));
	Set(p, 3, 2, 0, 0, 0, 0, 128);
	EXPECT_EQ(1, ComputeTransparency(p.data(), 3, -1));
}

TEST(TexturePixels, ALineOfTexelsIsNotSmoothed)
{
	auto p = Clear(4, 1);
	EXPECT_FALSE(ComputeSmoothEdges(p.data(), 4, 1));
	EXPECT_FALSE(ComputeSmoothEdges(p.data(), 1, 4));
}

// [rc4l] Round one opaque texel of a 4 by 4, the clear texels beside it take its colour and stay clear, and of the diagonal ones only the inner one does.
TEST(TexturePixels, ClearTexelsTakeANeighboursColour)
{
	auto p = Clear(4, 4);
	Set(p, 4, 1, 1, 200, 0, 0, 255);
	EXPECT_TRUE(ComputeSmoothEdges(p.data(), 4, 4));
	for (int y = 0; y < 4; y++)
		for (int x = 0; x < 4; x++)
		{
			const unsigned char *t = &p[(y * 4 + x) * 4];
			const bool touches = (x == 1 && y == 0) || (x == 0 && y == 1) || (x == 1 && y == 1) || (x == 2 && y == 1) || (x == 1 && y == 2) || (x == 2 && y == 2);
			EXPECT_EQ(touches ? 200 : 0, t[0]) << x << "," << y;
			EXPECT_EQ((x == 1 && y == 1) ? 255 : 0, t[3]) << x << "," << y;
		}
}

// [rc4l] Opaque texels along the edges reach the clear corners and edges of a 3 by 3 from each side.
TEST(TexturePixels, EdgeTexelsSmoothFromEverySide)
{
	auto p = Clear(3, 3);
	Set(p, 3, 1, 0, 10, 0, 0, 255);
	Set(p, 3, 0, 1, 20, 0, 0, 255);
	Set(p, 3, 2, 1, 30, 0, 0, 255);
	Set(p, 3, 1, 2, 40, 0, 0, 255);
	EXPECT_TRUE(ComputeSmoothEdges(p.data(), 3, 3));
	EXPECT_EQ(10, p[0]);                    // [rc4l] the top-left corner from its right
	EXPECT_EQ(10, p[(0 * 3 + 2) * 4]);      // [rc4l] the top-right corner from its left
	EXPECT_EQ(20, p[(2 * 3 + 0) * 4]);      // [rc4l] the bottom-left corner from above
	EXPECT_EQ(30, p[(2 * 3 + 2) * 4]);      // [rc4l] the bottom-right corner from above
	EXPECT_EQ(10, p[(1 * 3 + 1) * 4]);      // [rc4l] the middle from above
}

// [rc4l] A clear texel takes the first opaque neighbour it looks at: above, then left, then right, then below.
TEST(TexturePixels, ClearTexelsLookBelowLast)
{
	auto p = Clear(3, 3);
	Set(p, 3, 0, 1, 50, 0, 0, 255);
	Set(p, 3, 1, 2, 60, 0, 0, 255);
	EXPECT_TRUE(ComputeSmoothEdges(p.data(), 3, 3));
	EXPECT_EQ(50, p[0]);                    // [rc4l] the top-left corner from below
	EXPECT_EQ(50, p[(1 * 3 + 1) * 4]);      // [rc4l] the middle from its left, before below
	EXPECT_EQ(50, p[(2 * 3 + 0) * 4]);      // [rc4l] the bottom-left corner from above, before its right
	EXPECT_EQ(60, p[(2 * 3 + 2) * 4]);      // [rc4l] the bottom-right corner from its left
	auto q = Clear(3, 3);
	Set(q, 3, 1, 1, 70, 0, 0, 255);
	Set(q, 3, 2, 1, 80, 0, 0, 255);
	EXPECT_TRUE(ComputeSmoothEdges(q.data(), 3, 3));
	EXPECT_EQ(70, q[(0 * 3 + 1) * 4]);      // [rc4l] the top edge from below
	EXPECT_EQ(80, q[(0 * 3 + 2) * 4]);      // [rc4l] the top-right corner from below
	EXPECT_EQ(70, q[(2 * 3 + 1) * 4]);      // [rc4l] the bottom edge from above
}

TEST(TexturePixels, AnOpaquePictureHasNoClearTexels)
{
	std::vector<unsigned char> p(2 * 2 * 4, 255);
	EXPECT_FALSE(ComputeSmoothEdges(p.data(), 2, 2));
}

// [Doruk-Aksoy] A texture that might have holes keeps the flag only when its pixels show one, smoothed as they are read, as GL's ProcessData does.
TEST(TexturePixels, MaskedOnlyWhileThePixelsShowAHole)
{
	std::vector<unsigned char> opaque(2 * 2 * 4, 255);
	EXPECT_FALSE(ComputeTextureMasked(true, false, opaque.data(), 2, 2));
	auto holed = Clear(3, 3);
	Set(holed, 3, 1, 1, 90, 0, 0, 255);
	EXPECT_TRUE(ComputeTextureMasked(true, false, holed.data(), 3, 3));
	EXPECT_EQ(90, holed[(0 * 3 + 1) * 4]);
}

// [Doruk-Aksoy] One already known whole, or a camera's canvas, keeps its flag and its pixels untouched.
TEST(TexturePixels, MaskedLeftAloneWhenWholeOrACanvas)
{
	auto holed = Clear(3, 3);
	Set(holed, 3, 1, 1, 90, 0, 0, 255);
	EXPECT_FALSE(ComputeTextureMasked(false, false, holed.data(), 3, 3));
	EXPECT_TRUE(ComputeTextureMasked(true, true, holed.data(), 3, 3));
	EXPECT_FALSE(ComputeTextureMasked(false, true, holed.data(), 3, 3));
	EXPECT_EQ(0, holed[(0 * 3 + 1) * 4]);
}

// [rc4l] Rows 0-1 and 40-41 opaque in a 64-row picture are two bands, each at least two rows.
TEST(TexturePixels, OpaqueRowsMakeBands)
{
	auto p = Clear(2, 64);
	Set(p, 2, 1, 0, 0, 0, 0, 255);
	Set(p, 2, 0, 40, 0, 0, 0, 255);
	int bands[5][2];
	ASSERT_EQ(2, ComputeTextureBands(p.data(), 2, 64, bands));
	EXPECT_EQ(0, bands[0][0]); EXPECT_EQ(2, bands[0][1]);
	EXPECT_EQ(40, bands[1][0]); EXPECT_EQ(2, bands[1][1]);
}

// [rc4l] A gap of 16 rows or fewer joins its band to the one above, and a band reaching the bottom closes there.
TEST(TexturePixels, ShortGapsMergeBands)
{
	auto p = Clear(1, 40);
	for (int y : { 0, 1, 10, 11 }) Set(p, 1, 0, y, 0, 0, 0, 255);
	for (int y = 30; y < 40; y++) Set(p, 1, 0, y, 0, 0, 0, 255);
	int bands[5][2];
	ASSERT_EQ(2, ComputeTextureBands(p.data(), 1, 40, bands));
	EXPECT_EQ(0, bands[0][0]); EXPECT_EQ(12, bands[0][1]);
	EXPECT_EQ(30, bands[1][0]); EXPECT_EQ(10, bands[1][1]);
}

TEST(TexturePixels, OneWholeBandOrTooManyAreNotSplit)
{
	std::vector<unsigned char> full(1 * 8 * 4, 255);
	int bands[5][2];
	EXPECT_EQ(0, ComputeTextureBands(full.data(), 1, 8, bands));
	// [rc4l] Five bands 20 rows apart are more than splitting is worth.
	auto many = Clear(1, 100);
	for (int y = 0; y < 100; y += 20) Set(many, 1, 0, y, 0, 0, 0, 255);
	EXPECT_EQ(0, ComputeTextureBands(many.data(), 1, 100, bands));
}

// [rc4l] Entry 5 maps to itself at every light level and is bright, so it is lit; 6 darkens, and 0 is near black.
TEST(TexturePixels, FullbrightEntriesKeepTheirIndexAtEveryLevel)
{
	std::vector<unsigned char> colormap(256 * 32);
	for (int j = 0; j < 32; j++)
		for (int i = 0; i < 256; i++) colormap[i + j * 256] = (unsigned char)((i == 5 || i == 0 || j == 0) ? i : i + 1);
	std::vector<unsigned char> playpal(256 * 3, 200);
	playpal[0] = playpal[1] = playpal[2] = 0;
	bool lit[256];
	EXPECT_EQ(1, ComputeFullbrightEntries(colormap.data(), playpal.data(), lit));
	EXPECT_TRUE(lit[5]);
	EXPECT_FALSE(lit[6]);
	EXPECT_FALSE(lit[0]);
}

// [Doruk-Aksoy] How many of sizes' single-picture textures, each its own picture, one window takes under budget.
static size_t WindowOfSingles(const size_t *sizes, size_t count, size_t budget)
{
	DecodeWindow window;
	std::vector<const void *> added;
	for (size_t i = 0; i < count; i++)
	{
		const void *key = &sizes[i];
		if (!ComputeDecodeWindowAdd(window, &key, &sizes[i], 1, budget, added)) break;
	}
	return window.count;
}

// [Doruk-Aksoy] Pictures join a window while their bytes fit the budget, and the first always joins.
TEST(TexturePixels, DecodeWindowFillsTheBudget)
{
	const size_t bytes[] = { 40, 50, 20, 5 };
	EXPECT_EQ(2u, WindowOfSingles(bytes, 4, 100));
	EXPECT_EQ(4u, WindowOfSingles(bytes, 4, 115));
	EXPECT_EQ(1u, WindowOfSingles(bytes, 4, 10));
	EXPECT_EQ(0u, WindowOfSingles(bytes, 0, 100));
	const size_t empty[] = { 200, 0, 1 };
	EXPECT_EQ(2u, WindowOfSingles(empty, 3, 100));
}

// [Doruk-Aksoy] Guncaster decoded CHNGA0 once for each of the 331 composites drawing it; a window holds a shared part once and counts its bytes once.
TEST(TexturePixels, DecodeWindowHoldsASharedPictureOnce)
{
	int gun = 0, flash = 0, led = 0;
	const void *a[] = { &gun, &flash, &gun };
	const void *b[] = { &gun, &led };
	const void *c[] = { &gun };
	const size_t sizesA[] = { 60, 10, 60 }, sizesB[] = { 60, 20 }, sizesC[] = { 60 };
	DecodeWindow window;
	std::vector<const void *> added;
	EXPECT_TRUE(ComputeDecodeWindowAdd(window, a, sizesA, 3, 100, added));
	EXPECT_EQ(70u, window.bytes);
	EXPECT_EQ((std::vector<const void *>{ &gun, &flash }), added);
	EXPECT_TRUE(ComputeDecodeWindowAdd(window, b, sizesB, 2, 100, added));
	EXPECT_EQ(90u, window.bytes);
	EXPECT_TRUE(ComputeDecodeWindowAdd(window, c, sizesC, 1, 100, added));
	EXPECT_EQ(90u, window.bytes);
	EXPECT_EQ(3u, window.count);
	EXPECT_EQ((std::vector<const void *>{ &gun, &flash, &led }), added);
}

// [Doruk-Aksoy] A texture whose new pictures do not fit leaves the window as it was, and one reading nothing always fits.
TEST(TexturePixels, DecodeWindowRefusesWhatDoesNotFitAndTakesNothingThen)
{
	int x = 0, y = 0;
	const void *first[] = { &x };
	const void *second[] = { &x, &y };
	const size_t one[] = { 90 }, two[] = { 90, 20 };
	DecodeWindow window;
	std::vector<const void *> added;
	EXPECT_TRUE(ComputeDecodeWindowAdd(window, first, one, 1, 100, added));
	EXPECT_FALSE(ComputeDecodeWindowAdd(window, second, two, 2, 100, added));
	EXPECT_EQ(1u, window.count);
	EXPECT_EQ(90u, window.bytes);
	EXPECT_EQ(0u, window.held.count(&y));
	EXPECT_TRUE(ComputeDecodeWindowAdd(window, nullptr, nullptr, 0, 100, added));
	EXPECT_EQ(1u, added.size());
	DecodeWindow over;
	over.bytes = 150;
	over.count = 1;
	EXPECT_FALSE(ComputeDecodeWindowAdd(over, second + 1, two + 1, 1, 100, added));
}

// [Doruk-Aksoy] Only a decoded picture, untranslated and without hires, is copied beside others; a composite counts as decoded once all its parts are.
TEST(TexturePixels, CopiesBesideOnlyUntranslatedDecodedPictures)
{
	EXPECT_TRUE(ComputeCopiesBeside(0, true, false));
	EXPECT_FALSE(ComputeCopiesBeside(3, true, false));
	EXPECT_FALSE(ComputeCopiesBeside(0, false, false));
	EXPECT_FALSE(ComputeCopiesBeside(0, true, true));
}
// [Doruk-Aksoy] A copy that may run beside others is pooled unless an earlier copy, pooled or not, shares one of its textures.
TEST(TexturePixels, PooledCopiesShareNoTexture)
{
	int t[5];
	const bool beside[] = { true, true, false, true, true, true };
	const void *keys[] = { &t[0], &t[0], &t[1], &t[0], &t[2], &t[2], &t[2], &t[3], &t[3], &t[4], &t[1], &t[1] };
	const std::vector<bool> expect = { true, false, false, false, false, false };
	EXPECT_EQ(expect, ComputePooledCopies(beside, keys, 6));
	const void *apart[] = { &t[0], &t[0], &t[1], &t[2], &t[3], &t[4] };
	const std::vector<bool> all = { true, true, false };
	EXPECT_EQ(all, ComputePooledCopies(beside, apart, 3));
	EXPECT_TRUE(ComputePooledCopies(beside, keys, 0).empty());
}

// [Doruk-Aksoy] Only a translation that is not by luminance, on a texture that is not complex, leaves the true colours unread.
TEST(TexturePixels, ReadsTrueColorUnlessPaletteTranslated)
{
	EXPECT_TRUE(ComputeReadsTrueColor(false, 0, false));
	EXPECT_TRUE(ComputeReadsTrueColor(false, -3, false));
	EXPECT_TRUE(ComputeReadsTrueColor(true, 5, false));
	EXPECT_TRUE(ComputeReadsTrueColor(false, 5, true));
	EXPECT_FALSE(ComputeReadsTrueColor(false, 5, false));
}

// [Doruk-Aksoy] A partial translation needs it switched on, a picture of its own colours, not composited, and a real translation.
TEST(TexturePixels, UsesPartialTranslationOnlyWhenAllHold)
{
	EXPECT_TRUE(ComputeUsesPartialTranslation(true, false, false, 5));
	EXPECT_FALSE(ComputeUsesPartialTranslation(false, false, false, 5));
	EXPECT_FALSE(ComputeUsesPartialTranslation(true, true, false, 5));
	EXPECT_FALSE(ComputeUsesPartialTranslation(true, false, true, 5));
	EXPECT_FALSE(ComputeUsesPartialTranslation(true, false, false, 0));
	EXPECT_FALSE(ComputeUsesPartialTranslation(true, false, false, -1));
}

namespace {

// [Doruk-Aksoy] A picture as CreateTexBuffer copies it three ways: its own colours, on the base palette, and translated.
struct PartialPicture
{
	std::vector<unsigned char> own, flat, translated;

	void Add(const unsigned char ownRgba[4], const unsigned char base[4], const unsigned char trans[4])
	{
		own.insert(own.end(), ownRgba, ownRgba + 4);
		flat.insert(flat.end(), base, base + 4);
		translated.insert(translated.end(), trans, trans + 4);
	}

	std::vector<unsigned char> Run()
	{
		ComputePartialTranslation(own.data(), flat.data(), translated.data(), (int)own.size() / 4);
		return translated;
	}
};

const unsigned char kSuitGreen[4] = { 0, 167, 0, 255 };   // [Doruk-Aksoy] a suit index on the base palette
const unsigned char kSuitRed[4] = { 167, 0, 0, 255 };     // [Doruk-Aksoy] that index translated
const unsigned char kGold[4] = { 200, 160, 40, 255 };     // [Doruk-Aksoy] an index the translation leaves alone
const unsigned char kClear[4] = { 0, 0, 0, 0 };

} // namespace

// [Doruk-Aksoy] A Doom-format picture's own colours are its palette's, so its result is the translated picture byte for byte.
TEST(TexturePixels, PartialTranslationOfPalettedPictureIsTheTranslation)
{
	PartialPicture p;
	p.Add(kSuitGreen, kSuitGreen, kSuitRed);
	p.Add(kGold, kGold, kGold);
	p.Add(kClear, kClear, kClear);
	const std::vector<unsigned char> expected = p.translated;
	EXPECT_EQ(expected, p.Run());
}

// [Doruk-Aksoy] A translation that changes no index leaves every texel its own colour, partial alpha included.
TEST(TexturePixels, IdentityPartialTranslationKeepsOwnColours)
{
	const unsigned char ownGreen[4] = { 10, 180, 20, 255 };
	const unsigned char ownGold[4] = { 210, 150, 30, 128 };
	PartialPicture p;
	p.Add(ownGreen, kSuitGreen, kSuitGreen);
	p.Add(ownGold, kGold, kGold);
	const std::vector<unsigned char> expected = p.own;
	EXPECT_EQ(expected, p.Run());
}

// [Doruk-Aksoy] Unchanged indices keep their exact colour; changed ones take the translated colour, scaled, with the texel's own alpha.
TEST(TexturePixels, MixedPartialTranslation)
{
	const unsigned char ownGreen[4] = { 0, 167, 0, 200 };
	const unsigned char ownGold[4] = { 201, 161, 41, 255 };
	const unsigned char ownClear[4] = { 5, 6, 7, 0 };
	PartialPicture p;
	p.Add(ownGreen, kSuitGreen, kSuitRed);
	p.Add(ownGold, kGold, kGold);
	p.Add(ownClear, kSuitGreen, kSuitRed);
	const std::vector<unsigned char> out = p.Run();
	const std::vector<unsigned char> expected = { 167, 0, 0, 200, 201, 161, 41, 255, 5, 6, 7, 0 };
	EXPECT_EQ(expected, out);
}

// [Doruk-Aksoy] Two greens the palette matched to one index stay two shades, and a bright one clamps at full.
TEST(TexturePixels, PartialTranslationKeepsShadesOfOneIndex)
{
	const unsigned char bright[4] = { 0, 239, 0, 255 };
	const unsigned char dim[4] = { 0, 120, 0, 255 };
	const unsigned char base[4] = { 0, 160, 0, 255 };
	const unsigned char trans[4] = { 250, 100, 0, 255 };
	PartialPicture p;
	p.Add(bright, base, trans);
	p.Add(dim, base, trans);
	const std::vector<unsigned char> out = p.Run();
	EXPECT_EQ(255, out[0]);
	EXPECT_EQ(149, out[1]);
	EXPECT_EQ(0, out[2]);
	EXPECT_EQ(188, out[4]);
	EXPECT_EQ(75, out[5]);
	EXPECT_NE(out[1], out[5]);
}

// [Doruk-Aksoy] A changed index of black on the base palette has no brightness to scale by, so the texel takes the translated colour as is.
TEST(TexturePixels, PartialTranslationOfBlackIndexIsUnscaled)
{
	const unsigned char own[4] = { 3, 3, 3, 255 };
	const unsigned char base[4] = { 0, 0, 0, 255 };
	const unsigned char trans[4] = { 40, 0, 0, 255 };
	PartialPicture p;
	p.Add(own, base, trans);
	const std::vector<unsigned char> expected = { 40, 0, 0, 255 };
	EXPECT_EQ(expected, p.Run());
}

namespace {

uint32_t Rgb(int r, int g, int b) { return 0xFF000000u | ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b; }

// [Doruk-Aksoy] A test palette of 256 different colours.
std::vector<uint32_t> TestPalette()
{
	std::vector<uint32_t> pal(256);
	for (int i = 0; i < 256; i++) pal[i] = Rgb(i, 255 - i, (i * 7) & 255);
	return pal;
}

void MakeReference(const std::vector<uint32_t> &pal, ReferencePalette &out)
{
	std::vector<unsigned char> rgb;
	for (uint32_t c : pal) { rgb.push_back((unsigned char)(c >> 16)); rgb.push_back((unsigned char)(c >> 8)); rgb.push_back((unsigned char)c); }
	ComputeReferencePalette(rgb.data(), out);
}

int EntryOf(const ReferencePalette &ref, uint32_t c) { return ComputeReferenceEntry(ref, (c >> 16) & 255, (c >> 8) & 255, c & 255); }

void PutColour(std::vector<unsigned char> &p, uint32_t c, unsigned char a)
{
	p.push_back((unsigned char)(c >> 16));
	p.push_back((unsigned char)(c >> 8));
	p.push_back((unsigned char)c);
	p.push_back(a);
}

// [Doruk-Aksoy] Runs ComputeReferenceTranslation over `own` with the translation's changes found against `loaded`.
std::vector<unsigned char> RunReference(const std::vector<unsigned char> &own, const std::vector<uint32_t> &refPal, const std::vector<uint32_t> &loaded, const std::vector<uint32_t> &trans)
{
	ReferencePalette ref;
	MakeReference(refPal, ref);
	bool changed[256];
	ComputeChangedEntries(trans.data(), loaded.data(), changed);
	std::vector<unsigned char> out(own.size());
	ComputeReferenceTranslation(own.data(), out.data(), (int)own.size() / 4, ref, trans.data(), changed);
	return out;
}

} // namespace

// [Doruk-Aksoy] As MakeRemap: an exact colour of 1-255 is its entry, the lowest of duplicates, and any other colour the nearest of 1-254.
TEST(TexturePixels, ReferenceEntryIsExactFirst)
{
	std::vector<uint32_t> pal = TestPalette();
	pal[200] = pal[10];
	ReferencePalette ref;
	MakeReference(pal, ref);
	for (int i = 1; i < 256; i++) EXPECT_EQ(i == 200 ? 10 : i, EntryOf(ref, pal[i])) << i;
	EXPECT_NE(0, EntryOf(ref, pal[0]));
	EXPECT_NE(255, EntryOf(ref, pal[255] + 1));
	for (int c = 0; c < 0x1000000; c += 0x10307)
		EXPECT_EQ(zx::palette::ComputeBestColor(pal.data(), c >> 16, (c >> 8) & 255, c & 255, 1, 255), ComputeReferenceEntry(ref, c >> 16, (c >> 8) & 255, c & 255)) << c;
}

// [Doruk-Aksoy] A palette made again in place forgets the last one's answers.
TEST(TexturePixels, ReferencePaletteMadeAgainForgetsAnswers)
{
	std::vector<uint32_t> pal = TestPalette();
	ReferencePalette ref;
	MakeReference(pal, ref);
	EXPECT_EQ(50, EntryOf(ref, pal[50]));
	std::swap(pal[50], pal[60]);
	MakeReference(pal, ref);
	EXPECT_EQ(60, EntryOf(ref, pal[60]));
}

// [Doruk-Aksoy] Only an RGB change counts, never entry 0's, and no translation changes nothing.
TEST(TexturePixels, ChangedEntriesByColourOnly)
{
	std::vector<uint32_t> base = TestPalette(), trans = base;
	trans[0] = Rgb(255, 0, 0);
	trans[5] = base[5] & 0x00FFFFFF;
	trans[6] = Rgb(1, 2, 3);
	bool changed[256];
	ComputeChangedEntries(trans.data(), base.data(), changed);
	for (int i = 0; i < 256; i++) EXPECT_EQ(i == 6, changed[i]) << i;
	ComputeChangedEntries(nullptr, base.data(), changed);
	for (int i = 0; i < 256; i++) EXPECT_FALSE(changed[i]) << i;
}

// [Doruk-Aksoy] With the reference palette the loaded one, a paletted picture comes out byte for byte as fua_partialtranslations draws it.
TEST(TexturePixels, ReferenceEqualToLoadedIsPartialTranslation)
{
	const std::vector<uint32_t> pal = TestPalette();
	std::vector<uint32_t> trans = pal;
	for (int i = 112; i < 128; i++) trans[i] = Rgb(40 + i, 20, 200 - i);
	std::vector<unsigned char> own;
	for (int i = 0; i < 256; i++) PutColour(own, pal[i], 255);
	unsigned int seed = 12345;
	for (int i = 0; i < 4000; i++)
	{
		seed = seed * 1103515245u + 12345u;
		const unsigned char alphas[4] = { 0, 100, 200, 255 };
		PutColour(own, Rgb((seed >> 8) & 255, (seed >> 16) & 255, (seed >> 24) & 255), alphas[(seed >> 4) & 3]);
	}

	ReferencePalette ref;
	MakeReference(pal, ref);
	std::vector<unsigned char> flat, translated;
	for (size_t t = 0; t < own.size(); t += 4)
	{
		const int entry = own[t + 3] == 0 ? 0 : ComputeReferenceEntry(ref, own[t], own[t + 1], own[t + 2]);
		PutColour(flat, entry ? pal[entry] : 0, entry ? 255 : 0);
		PutColour(translated, entry ? trans[entry] : 0, entry ? 255 : 0);
	}
	ComputePartialTranslation(own.data(), flat.data(), translated.data(), (int)own.size() / 4);

	EXPECT_EQ(translated, RunReference(own, pal, pal, trans));
}

// [Doruk-Aksoy] A loaded palette that retints 112-127 (Eviternity's teal) moves no texel into or out of the translated range.
TEST(TexturePixels, RetintedLoadedPaletteKeepsReferenceRange)
{
	const std::vector<uint32_t> refPal = TestPalette();
	std::vector<uint32_t> loaded = refPal;
	for (int i = 112; i < 128; i++) loaded[i] = Rgb(0, 40 + 8 * (i - 112), 30 + 7 * (i - 112));
	std::vector<uint32_t> trans = loaded;
	for (int i = 112; i < 128; i++) trans[i] = Rgb(20 + 10 * (i - 112), 0, 0);

	ReferencePalette ref;
	MakeReference(refPal, ref);
	const int tealEntry = EntryOf(ref, loaded[115]);
	EXPECT_TRUE(tealEntry < 112 || tealEntry > 127) << tealEntry;

	std::vector<unsigned char> own;
	PutColour(own, refPal[113], 255);
	PutColour(own, loaded[115], 255);
	const std::vector<unsigned char> expected = { 30, 0, 0, 255, own[4], own[5], own[6], 255 };
	EXPECT_EQ(expected, RunReference(own, refPal, loaded, trans));
}

// [Doruk-Aksoy] An identity sub-range inside a full-range table (DnD's "3:8=3:8") keeps those texels' own colours.
TEST(TexturePixels, IdentitySubRangeKeepsOwnColour)
{
	const std::vector<uint32_t> pal = TestPalette();
	std::vector<uint32_t> trans = pal;
	for (int i = 112; i < 128; i++) if (i < 115 || i > 117) trans[i] = Rgb(200, 0, 200);

	std::vector<unsigned char> own;
	PutColour(own, pal[116], 255);
	PutColour(own, pal[120], 180);
	const std::vector<unsigned char> expected = { own[0], own[1], own[2], 255, 200, 0, 200, 180 };
	EXPECT_EQ(expected, RunReference(own, pal, pal, trans));
}
