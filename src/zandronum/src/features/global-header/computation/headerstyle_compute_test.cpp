// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "gtest/gtest.h"
#include "features/global-header/computation/headerstyle_compute.h"

#include <cstddef>
#include <initializer_list>
#include <string>

using zx::ComputeApplyHeaderStyle;
using zx::ComputeDefaultHeaderStyle;
using zx::ComputeHeaderPillColors;
using zx::ComputeHeaderPillTextColor;
using zx::ComputeHeaderPillPictures;
using zx::ComputeHeaderTabLabel;
using zx::ComputeHeaderTabPicture;
using zx::ComputeHeaderTabSizingPicture;
using zx::ComputeStyledHeaderMetrics;
using zx::DefaultHeaderMetrics;
using zx::HeaderMetrics;
using zx::HeaderRect;
using zx::HeaderStyle;
using zx::HeaderStyleError;
using zx::HeaderTab;
using zx::MenuClearanceY;
using zx::PanelColor;
using zx::ReachTint;

namespace
{

void ExpectColor(const PanelColor &c, int r, int g, int b, int a)
{
	EXPECT_EQ(c.r, r);
	EXPECT_EQ(c.g, g);
	EXPECT_EQ(c.b, b);
	EXPECT_EQ(c.a, a);
}

// [Doruk-Aksoy] Applies `text` to the default style and expects it to parse.
HeaderStyle Apply(const std::string &text)
{
	HeaderStyle s = ComputeDefaultHeaderStyle();
	HeaderStyleError err;
	EXPECT_TRUE(ComputeApplyHeaderStyle(text, s, err)) << "line " << err.line << ": " << err.message;
	return s;
}

// [Doruk-Aksoy] Applies `text` to the default style, expects it to fail, and returns the error.
HeaderStyleError Reject(const std::string &text)
{
	HeaderStyle s = ComputeDefaultHeaderStyle();
	HeaderStyleError err;
	EXPECT_FALSE(ComputeApplyHeaderStyle(text, s, err)) << text;
	return err;
}

const int kSmallFontHeight = 9;

} // namespace

// ---------------------------------------------------------------- the default look

TEST(HeaderStyle, DefaultPillsAreTheColoursTheBarShippedWith)
{
	const HeaderStyle s = ComputeDefaultHeaderStyle();
	PanelColor top, bottom;

	ComputeHeaderPillColors(s, false, false, ReachTint::Neutral, top, bottom);
	ExpectColor(top, 38, 38, 62, 190);
	ExpectColor(bottom, 19, 19, 43, 205);

	ComputeHeaderPillColors(s, false, true, ReachTint::Neutral, top, bottom);
	ExpectColor(top, 62, 62, 86, 190);
	ExpectColor(bottom, 31, 31, 55, 205);

	ComputeHeaderPillColors(s, true, true, ReachTint::Neutral, top, bottom);
	ExpectColor(top, 96, 96, 120, 235);
	ExpectColor(bottom, 48, 48, 72, 245);
}

TEST(HeaderStyle, DefaultReachTintsAreTheShippedColoursDimmedOffTheLitTab)
{
	const HeaderStyle s = ComputeDefaultHeaderStyle();
	PanelColor top, bottom;

	ComputeHeaderPillColors(s, true, false, ReachTint::Green, top, bottom);
	ExpectColor(top, 46, 160, 72, 235);
	ExpectColor(bottom, 23, 80, 48, 245);

	ComputeHeaderPillColors(s, false, true, ReachTint::Orange, top, bottom);
	ExpectColor(top, 190 * 78 / 100, 116 * 78 / 100, 32 * 78 / 100, 190);

	ComputeHeaderPillColors(s, false, false, ReachTint::Grey, top, bottom);
	ExpectColor(top, 74 * 58 / 100, 74 * 58 / 100, 80 * 58 / 100, 190);
	ExpectColor(bottom, (74 * 58 / 100) / 2, (74 * 58 / 100) / 2, (80 * 58 / 100) / 2 + 12, 205);
}

TEST(HeaderStyle, DefaultMetricsAreUnchangedForTheSmallFont)
{
	const HeaderMetrics d = DefaultHeaderMetrics();
	const HeaderMetrics m = ComputeStyledHeaderMetrics(ComputeDefaultHeaderStyle(), kSmallFontHeight);

	EXPECT_EQ(m.barH, d.barH);
	EXPECT_EQ(m.tabH, d.tabH);
	EXPECT_EQ(m.zoomPercent, d.zoomPercent);
	EXPECT_EQ(MenuClearanceY(m), MenuClearanceY(d));
}

TEST(HeaderStyle, DefaultTextColoursFollowTheState)
{
	const HeaderStyle s = ComputeDefaultHeaderStyle();

	EXPECT_EQ(ComputeHeaderPillTextColor(s, false, false, true), "Gray");
	EXPECT_EQ(ComputeHeaderPillTextColor(s, false, true, true), "White");
	EXPECT_EQ(ComputeHeaderPillTextColor(s, true, false, true), "White");
	EXPECT_EQ(ComputeHeaderPillTextColor(s, true, true, false), "DarkGray");
}

TEST(HeaderStyle, TheDocumentedExampleIsTheDefaultLook)
{
	// [Doruk-Aksoy] The example in docs/modding/lumps/FUAHEADR.html, which says copying it changes nothing.
	const HeaderStyle s = Apply(
		"visible true\n"
		"zoom 125\n"
		"bar { top \"1A1B26\" 0.886 bottom \"0C0C13\" 0.94 edge \"788CC8\" 0.75 }\n"
		"pill normal { top \"26263E\" 0.745 bottom \"13132B\" 0.804 text \"Gray\" }\n"
		"pill hot { top \"3E3E56\" 0.745 bottom \"1F1F37\" 0.804 text \"White\" }\n"
		"pill lit { top \"606078\" 0.92 bottom \"303048\" 0.96 text \"White\" }\n"
		"pill disabled { text \"DarkGray\" }\n"
		"tooltip { back \"12131A\" 0.94 edge \"7882A5\" 0.55 title \"White\" text \"Gray\" }\n"
		"reach { tint true online \"2EA048\" lan \"BE7420\" offline \"4A4A50\" }\n");
	const HeaderStyle d = ComputeDefaultHeaderStyle();

	const PanelColor *got[] = { &s.barTop, &s.barBottom, &s.edge, &s.normal.top, &s.normal.bottom, &s.hot.top,
		&s.hot.bottom, &s.lit.top, &s.lit.bottom, &s.tipBack, &s.tipEdge, &s.reachOnline, &s.reachLan, &s.reachOffline };
	const PanelColor *want[] = { &d.barTop, &d.barBottom, &d.edge, &d.normal.top, &d.normal.bottom, &d.hot.top,
		&d.hot.bottom, &d.lit.top, &d.lit.bottom, &d.tipBack, &d.tipEdge, &d.reachOnline, &d.reachLan, &d.reachOffline };
	for (size_t i = 0; i < sizeof got / sizeof got[0]; ++i)
		ExpectColor(*got[i], want[i]->r, want[i]->g, want[i]->b, want[i]->a);

	EXPECT_EQ(ComputeStyledHeaderMetrics(s, kSmallFontHeight).zoomPercent, DefaultHeaderMetrics().zoomPercent);
	EXPECT_EQ(s.normal.text, d.normal.text);
	EXPECT_EQ(s.hot.text, d.hot.text);
	EXPECT_EQ(s.lit.text, d.lit.text);
	EXPECT_EQ(s.disabledText, d.disabledText);
	EXPECT_EQ(s.tipTitle, d.tipTitle);
	EXPECT_EQ(s.tipText, d.tipText);
}

// ---------------------------------------------------------------- metrics

TEST(HeaderStyle, ATallFontGrowsThePillAndTheBarByTheSameAmount)
{
	const HeaderMetrics d = DefaultHeaderMetrics();
	const HeaderMetrics m = ComputeStyledHeaderMetrics(ComputeDefaultHeaderStyle(), 20);

	EXPECT_EQ(m.tabH, 26);
	EXPECT_EQ(m.barH - d.barH, m.tabH - d.tabH);
	EXPECT_GT(MenuClearanceY(m), MenuClearanceY(d));
}

TEST(HeaderStyle, ZoomReplacesTheShippedZoomOnlyWhenSet)
{
	const HeaderStyle s = Apply("zoom 150");
	EXPECT_EQ(ComputeStyledHeaderMetrics(s, kSmallFontHeight).zoomPercent, 150);
}

// ---------------------------------------------------------------- pills

TEST(HeaderStyle, PillStatesTakeTheLumpsColoursAndText)
{
	const HeaderStyle s = Apply(
		"pill normal { top \"102030\" 0.5 bottom 405060 text Red }\n"
		"pill hot { top #708090 bottom A0B0C0 1 text Gold }\n"
		"pill lit { top D0E0F0 0 bottom 010203 text Green }\n"
		"pill disabled { text Black }\n");

	PanelColor top, bottom;
	ComputeHeaderPillColors(s, false, false, ReachTint::Neutral, top, bottom);
	ExpectColor(top, 0x10, 0x20, 0x30, 128);
	ExpectColor(bottom, 0x40, 0x50, 0x60, 205);

	ComputeHeaderPillColors(s, false, true, ReachTint::Neutral, top, bottom);
	ExpectColor(top, 0x70, 0x80, 0x90, 190);
	ExpectColor(bottom, 0xA0, 0xB0, 0xC0, 255);

	ComputeHeaderPillColors(s, true, false, ReachTint::Neutral, top, bottom);
	ExpectColor(top, 0xD0, 0xE0, 0xF0, 0);

	EXPECT_EQ(ComputeHeaderPillTextColor(s, false, false, true), "Red");
	EXPECT_EQ(ComputeHeaderPillTextColor(s, false, true, true), "Gold");
	EXPECT_EQ(ComputeHeaderPillTextColor(s, true, false, true), "Green");
	EXPECT_EQ(ComputeHeaderPillTextColor(s, false, false, false), "Black");
}

TEST(HeaderStyle, ReachColoursAreThemedAndTheTintCanBeTurnedOff)
{
	HeaderStyle s = Apply("reach { online 00FF00 lan FF8000 offline 808080 }");
	PanelColor top, bottom;

	ComputeHeaderPillColors(s, true, false, ReachTint::Green, top, bottom);
	ExpectColor(top, 0, 255, 0, 235);
	ComputeHeaderPillColors(s, true, false, ReachTint::Orange, top, bottom);
	ExpectColor(top, 255, 128, 0, 235);
	ComputeHeaderPillColors(s, true, false, ReachTint::Grey, top, bottom);
	ExpectColor(top, 128, 128, 128, 235);

	for (const char *off : { "reach { tint false }", "reach { tint OFF }" })
	{
		s = Apply(off);
		EXPECT_FALSE(s.reachTint);
		ComputeHeaderPillColors(s, true, false, ReachTint::Green, top, bottom);
		ExpectColor(top, 96, 96, 120, 235);
	}

	for (const char *on : { "reach { tint true }", "reach { tint on }" })
	{
		s.reachTint = false;
		HeaderStyleError err;
		EXPECT_TRUE(ComputeApplyHeaderStyle(on, s, err));
		EXPECT_TRUE(s.reachTint);
	}
}

// ---------------------------------------------------------------- bar, tooltip, font

TEST(HeaderStyle, BarTooltipAndFontKeysLand)
{
	const HeaderStyle s = Apply(
		"font \"BigFont\"\n"
		"bar { top 010101 0.2 bottom 020202 edge 030303 0.4 }\n"
		"tooltip { font ConFont back 040404 0.6 edge 050505 title Yellow text Tan }\n");

	EXPECT_EQ(s.font, "BigFont");
	ExpectColor(s.barTop, 1, 1, 1, 51);
	ExpectColor(s.barBottom, 2, 2, 2, 240);
	ExpectColor(s.edge, 3, 3, 3, 102);
	EXPECT_EQ(s.tipFont, "ConFont");
	ExpectColor(s.tipBack, 4, 4, 4, 153);
	ExpectColor(s.tipEdge, 5, 5, 5, 140);
	EXPECT_EQ(s.tipTitle, "Yellow");
	EXPECT_EQ(s.tipText, "Tan");
}

// ---------------------------------------------------------------- labels

TEST(HeaderStyle, TabLabelsReplaceTheEnginesOnlyWhereGiven)
{
	const HeaderStyle s = Apply(
		"tab mainmenu { label \"Home\" }\n"
		"tab ONLINE { label \"$FUA_ONLINE\" }\n"
		"tab continue { label \"Resume\" disconnect \"Leave\" }\n");

	EXPECT_EQ(ComputeHeaderTabLabel(s, 0, false, "Main Menu"), "Home");
	EXPECT_EQ(ComputeHeaderTabLabel(s, 1, false, "Play Online!"), "$FUA_ONLINE");
	EXPECT_EQ(ComputeHeaderTabLabel(s, 2, false, "Continue"), "Resume");
	EXPECT_EQ(ComputeHeaderTabLabel(s, 2, true, "Disconnect"), "Leave");

	// [Doruk-Aksoy] The disconnect flag only means something on the Continue tab.
	EXPECT_EQ(ComputeHeaderTabLabel(s, 0, true, "Main Menu"), "Home");
}

TEST(HeaderStyle, TabLabelsFallBackToTheEngineAndOutOfRangeTabsAreTheEngines)
{
	const HeaderStyle s = ComputeDefaultHeaderStyle();

	EXPECT_EQ(ComputeHeaderTabLabel(s, 0, false, "Main Menu"), "Main Menu");
	EXPECT_EQ(ComputeHeaderTabLabel(s, static_cast<int>(HeaderTab::Continue), true, "Disconnect"), "Disconnect");
	EXPECT_EQ(ComputeHeaderTabLabel(s, -1, false, "x"), "x");
	EXPECT_EQ(ComputeHeaderTabLabel(s, zx::kHeaderTabCount, false, "y"), "y");
}

// ---------------------------------------------------------------- tokens

TEST(HeaderStyle, CommentsSeparatorsAndCaseAreIgnored)
{
	const HeaderStyle s = Apply(
		"// a line comment\r\n"
		"/* a block\n comment */ ZOOM 200;\n"
		"Font SmallFont// trailing\n"
		"BAR{TOP 112233,0.5}");

	EXPECT_EQ(s.zoomPercent, 200);
	EXPECT_EQ(s.font, "SmallFont");
	ExpectColor(s.barTop, 0x11, 0x22, 0x33, 128);
}

TEST(HeaderStyle, AnEmptyLumpChangesNothing)
{
	const HeaderStyle s = Apply("  \n// nothing\n");
	EXPECT_EQ(s.zoomPercent, 0);
	EXPECT_TRUE(s.font.empty());
}

TEST(HeaderStyle, AWordEndsAtAQuoteOrABlockComment)
{
	const HeaderStyle s = Apply("zoom 150\"font\"BigFont tab mainmenu { label Home/**/}");
	EXPECT_EQ(s.zoomPercent, 150);
	EXPECT_EQ(s.font, "BigFont");
	EXPECT_EQ(s.labels[0], "Home");
}

TEST(HeaderStyle, ASlashThatStartsNoCommentStaysInTheWord)
{
	EXPECT_EQ(Apply("font a/b").font, "a/b");
	EXPECT_EQ(Apply("font Big/").font, "Big/");
}

TEST(HeaderStyle, LinesAreCountedInsideStringsAndComments)
{
	EXPECT_EQ(Reject("font \"a\nb\"\nbogus").line, 3);
	EXPECT_EQ(Reject("/*\n*/\nbogus").line, 3);
}

TEST(HeaderStyle, UnterminatedCommentsAndStringsAreRejectedOnTheLineTheyOpen)
{
	HeaderStyleError err = Reject("zoom 100\n/* never closed\n\n");
	EXPECT_EQ(err.line, 2);
	EXPECT_EQ(err.message, "unterminated comment");

	err = Reject("\n\nfont \"BigFont\n");
	EXPECT_EQ(err.line, 3);
	EXPECT_EQ(err.message, "unterminated string");
}

// ---------------------------------------------------------------- rejection

TEST(HeaderStyle, ARejectedLumpLeavesTheStyleUntouched)
{
	HeaderStyle s = ComputeDefaultHeaderStyle();
	HeaderStyleError err;

	EXPECT_FALSE(ComputeApplyHeaderStyle("zoom 150\nfont BigFont\nwhatever", s, err));
	EXPECT_EQ(err.line, 3);
	EXPECT_EQ(s.zoomPercent, 0);
	EXPECT_TRUE(s.font.empty());
}

TEST(HeaderStyle, LumpsApplyOnTopOfEachOther)
{
	HeaderStyle s = ComputeDefaultHeaderStyle();
	HeaderStyleError err;

	EXPECT_TRUE(ComputeApplyHeaderStyle("zoom 150 font BigFont", s, err));
	EXPECT_TRUE(ComputeApplyHeaderStyle("zoom 100", s, err));
	EXPECT_EQ(s.zoomPercent, 100);
	EXPECT_EQ(s.font, "BigFont");
}

TEST(HeaderStyle, MalformedLumpsSayWhatWasWrong)
{
	struct Case
	{
		const char *text;
		const char *message;
	};

	const Case cases[] = {
		{ "{", "expected a keyword" },
		{ "colour 112233", "unknown keyword 'colour'" },
		{ "zoom", "expected a number" },
		{ "zoom big", "'big' is not a number" },
		{ "zoom \"\"", "'' is not a number" },
		{ "zoom 49", "zoom must be a whole percentage from 50 to 400" },
		{ "zoom 401", "zoom must be a whole percentage from 50 to 400" },
		{ "zoom 125.5", "zoom must be a whole percentage from 50 to 400" },
		{ "zoom nan", "zoom must be a whole percentage from 50 to 400" },
		{ "font \"\"", "empty font name" },
		{ "font", "expected font name" },
		{ "bar top 112233", "expected '{' after bar" },
		{ "bar { top 112233", "expected a key or '}'" },
		{ "bar { top }", "expected a colour" },
		{ "bar { top 12345 }", "'12345' is not a colour, expected RRGGBB" },
		{ "bar { top #1122334 }", "'#1122334' is not a colour, expected RRGGBB" },
		{ "bar { top 11223G }", "'11223G' is not a colour, expected RRGGBB" },
		{ "bar { top 112233 1.5 }", "alpha must be between 0 and 1" },
		{ "bar { top 112233 -0.1 }", "alpha must be between 0 and 1" },
		{ "bar { top 112233 nan }", "alpha must be between 0 and 1" },
		{ "bar { top 112233 \"\" }", "unknown key '' in bar" },
		{ "bar { shine 112233 }", "unknown key 'shine' in bar" },
		{ "pill", "expected normal, hot, lit or disabled" },
		{ "pill pressed { }", "unknown pill state 'pressed', expected normal, hot, lit or disabled" },
		{ "pill normal { glow 112233 }", "unknown key 'glow' in pill" },
		{ "pill disabled { top 112233 }", "unknown key 'top' in pill disabled" },
		{ "pill hot { text \"\" }", "empty colour name" },
		{ "tooltip { size 3 }", "unknown key 'size' in tooltip" },
		{ "reach { tint maybe }", "'maybe' is not true or false" },
		{ "reach { tint }", "expected true or false" },
		{ "reach { online 00FF00 0.5 }", "unknown key '0.5' in reach" },
		{ "reach { wan 00FF00 }", "unknown key 'wan' in reach" },
		{ "tab", "expected mainmenu, online or continue" },
		{ "tab options { }", "unknown tab 'options', expected mainmenu, online or continue" },
		{ "tab online { disconnect \"Leave\" }", "unknown key 'disconnect' in tab" },
		{ "tab online { label \"\" }", "empty label" },
	};

	for (const Case &c : cases)
	{
		const HeaderStyleError err = Reject(c.text);
		EXPECT_EQ(err.message, c.message) << c.text;
		EXPECT_EQ(err.line, 1) << c.text;
	}
}

TEST(HeaderStyle, AnErrorAtTheEndOfTheLumpPointsAtItsLastLine)
{
	const HeaderStyleError err = Reject("bar\n{\n  top 112233\n");
	EXPECT_EQ(err.line, 3);
	EXPECT_EQ(err.message, "expected a key or '}'");
}

// ---------------------------------------------------------------- pictures

TEST(HeaderStyle, TheBarPictureTilesUnlessItSaysStretch)
{
	EXPECT_TRUE(ComputeDefaultHeaderStyle().barTile);
	EXPECT_TRUE(ComputeDefaultHeaderStyle().barPicture.empty());

	HeaderStyle s = Apply("bar { picture \"M_BAR\" top 112233 }");
	EXPECT_EQ(s.barPicture, "M_BAR");
	EXPECT_TRUE(s.barTile);
	ExpectColor(s.barTop, 0x11, 0x22, 0x33, 226);

	s = Apply("bar { picture M_BAR STRETCH }");
	EXPECT_FALSE(s.barTile);

	HeaderStyleError err;
	EXPECT_TRUE(ComputeApplyHeaderStyle("bar { picture M_BAR tile }", s, err));
	EXPECT_TRUE(s.barTile);
}

TEST(HeaderStyle, PillPicturesFallBackToNormalsAndAGradientWithoutAny)
{
	const HeaderStyle none = ComputeDefaultHeaderStyle();
	EXPECT_EQ(ComputeHeaderPillPictures(none, false, false), nullptr);
	EXPECT_EQ(ComputeHeaderPillPictures(none, true, true), nullptr);

	const HeaderStyle s = Apply(
		"pill normal { left PL middle PM right PR }\n"
		"pill hot { middle PHM }\n");
	EXPECT_EQ(ComputeHeaderPillPictures(s, false, false), &s.normal);
	EXPECT_EQ(ComputeHeaderPillPictures(s, false, true), &s.hot);
	EXPECT_EQ(ComputeHeaderPillPictures(s, true, true), &s.normal);
	EXPECT_EQ(s.normal.left, "PL");
	EXPECT_EQ(s.normal.right, "PR");
	EXPECT_EQ(s.hot.middle, "PHM");
}

TEST(HeaderStyle, TabPicturesFollowTheStateAndDisconnectNeverBorrowsContinues)
{
	const HeaderStyle s = Apply(
		"tab mainmenu { picture HOME picturehot HOMEH picturelit HOMEL }\n"
		"tab online { picturehot NETH }\n"
		"tab continue { picture CONT }\n");

	EXPECT_EQ(ComputeHeaderTabPicture(s, 0, false, false, false), "HOME");
	EXPECT_EQ(ComputeHeaderTabPicture(s, 0, false, false, true), "HOMEH");
	EXPECT_EQ(ComputeHeaderTabPicture(s, 0, false, true, true), "HOMEL");
	EXPECT_EQ(ComputeHeaderTabSizingPicture(s, 0, false), "HOME");

	// [Doruk-Aksoy] A hot picture without a base one is ignored, so the tab keeps its text.
	EXPECT_EQ(ComputeHeaderTabPicture(s, 1, false, false, true), "");

	EXPECT_EQ(ComputeHeaderTabPicture(s, 2, false, false, false), "CONT");
	EXPECT_EQ(ComputeHeaderTabPicture(s, 2, true, false, false), "");
	EXPECT_EQ(ComputeHeaderTabSizingPicture(s, 2, true), "");

	const HeaderStyle d = Apply("tab continue { picture CONT disconnectpicture LEAVE picturehot CONTH }");
	EXPECT_EQ(ComputeHeaderTabPicture(d, 2, true, false, true), "LEAVE");
	EXPECT_EQ(ComputeHeaderTabSizingPicture(d, 2, true), "LEAVE");

	EXPECT_EQ(ComputeHeaderTabPicture(s, -1, false, false, false), "");
	EXPECT_EQ(ComputeHeaderTabSizingPicture(s, zx::kHeaderTabCount, false), "");
}

TEST(HeaderStyle, MalformedPictureKeysSayWhatWasWrong)
{
	struct Case
	{
		const char *text;
		const char *message;
	};

	const Case cases[] = {
		{ "bar { picture }", "expected picture name" },
		{ "bar { picture \"\" }", "empty picture name" },
		{ "pill hot { left A right B }", "pill hot has end pictures but no middle" },
		{ "pill normal { right B }", "pill normal has end pictures but no middle" },
		{ "pill disabled { middle A }", "unknown key 'middle' in pill disabled" },
		{ "tab online { disconnectpicture A }", "unknown key 'disconnectpicture' in tab" },
	};

	for (const Case &c : cases)
		EXPECT_EQ(Reject(c.text).message, c.message) << c.text;
}

// ---------------------------------------------------------------- slices and tiles

TEST(HeaderStyle, PillCapsKeepTheirAspectAndTheMiddleFillsBetween)
{
	using zx::ComputeHeaderPillSlices;
	using zx::HeaderSlices;

	// [Doruk-Aksoy] Caps 8x16 and 4x16 on a pill 20 tall come out 10 and 5 wide.
	const HeaderSlices s = ComputeHeaderPillSlices(HeaderRect(100, 7, 60, 20), 8, 16, 4, 16);
	EXPECT_EQ(s.left.x, 100);
	EXPECT_EQ(s.left.w, 10);
	EXPECT_EQ(s.middle.x, 110);
	EXPECT_EQ(s.middle.w, 45);
	EXPECT_EQ(s.right.x, 155);
	EXPECT_EQ(s.right.w, 5);
	EXPECT_EQ(s.middle.y, 7);
	EXPECT_EQ(s.right.h, 20);

	const HeaderSlices bare = ComputeHeaderPillSlices(HeaderRect(0, 0, 30, 10), 0, 0, 5, 0);
	EXPECT_EQ(bare.left.w, 0);
	EXPECT_EQ(bare.right.w, 0);
	EXPECT_EQ(bare.middle.w, 30);
}

TEST(HeaderStyle, CapsWiderThanThePillShareIt)
{
	const zx::HeaderSlices s = zx::ComputeHeaderPillSlices(HeaderRect(0, 0, 12, 16), 16, 16, 8, 16);
	EXPECT_EQ(s.left.w, 8);
	EXPECT_EQ(s.right.w, 4);
	EXPECT_EQ(s.middle.w, 0);
	EXPECT_EQ(s.right.x, 8);
}

TEST(HeaderStyle, TilesAreScaledToTheBarsHeightAndNeverVanish)
{
	using zx::ComputeHeaderTileWidth;

	EXPECT_EQ(ComputeHeaderTileWidth(64, 32, 48), 96);
	EXPECT_EQ(ComputeHeaderTileWidth(1, 64, 10), 1);
	EXPECT_EQ(ComputeHeaderTileWidth(64, 0, 48), 1);
	EXPECT_EQ(ComputeHeaderTileWidth(0, 32, 48), 1);
	EXPECT_EQ(ComputeHeaderTileWidth(64, 32, 0), 1);
}

// ---------------------------------------------------------------- visibility

TEST(HeaderStyle, AHiddenBarMovesNoMenuDown)
{
	const HeaderMetrics m = DefaultHeaderMetrics();
	const HeaderStyle shown = ComputeDefaultHeaderStyle();
	EXPECT_TRUE(shown.visible);
	EXPECT_EQ(zx::ComputeStyledMenuClearance(shown, m), MenuClearanceY(m));

	const HeaderStyle hidden = Apply("visible false");
	EXPECT_FALSE(hidden.visible);
	EXPECT_EQ(zx::ComputeStyledMenuClearance(hidden, m), 0);

	EXPECT_EQ(Reject("visible maybe").message, "'maybe' is not true or false");
}

// ---------------------------------------------------------------- the prompts and panel menus

TEST(HeaderStyle, PanelsKeepTheirOwnColoursUntilTheBarsChange)
{
	const zx::MenuPanelLook shipped = zx::ComputeDefaultMenuPanelLook();

	const zx::MenuPanelLook look = zx::ComputeHeaderPanelLook(Apply("zoom 200 bar { edge FF0000 }"), shipped);
	ExpectColor(look.top, 26, 28, 40, 236);
	ExpectColor(look.bottom, 8, 9, 15, 248);
	EXPECT_EQ(look.text, "White");
}

TEST(HeaderStyle, PanelsTakeTheBarsColoursAtTheirOwnOpacityAndTheLitPillsText)
{
	const zx::MenuPanelLook shipped = zx::ComputeDefaultMenuPanelLook();

	zx::MenuPanelLook look = zx::ComputeHeaderPanelLook(Apply("bar { top 102030 0 bottom 405060 0.1 } pill lit { text Gold }"), shipped);
	ExpectColor(look.top, 16, 32, 48, 236);
	ExpectColor(look.bottom, 64, 80, 96, 248);
	EXPECT_EQ(look.text, "Gold");

	look = zx::ComputeHeaderPanelLook(Apply("bar { bottom 405060 }"), shipped);
	ExpectColor(look.top, 26, 27, 38, 236);
	ExpectColor(look.bottom, 64, 80, 96, 248);
}
