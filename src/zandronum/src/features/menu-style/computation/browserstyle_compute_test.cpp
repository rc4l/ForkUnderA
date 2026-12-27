// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "gtest/gtest.h"
#include "features/menu-style/computation/browserstyle_compute.h"

#include <cstddef>
#include <initializer_list>
#include <string>

using namespace zx;

namespace
{

// [Doruk-Aksoy] Applies `text` to the default style and expects it to parse.
BrowserStyle Apply(const std::string &text)
{
	BrowserStyle s = ComputeDefaultBrowserStyle();
	StyleLumpError err;
	EXPECT_TRUE(ComputeApplyBrowserStyle(text, s, err)) << "line " << err.line << ": " << err.message;
	return s;
}

const SkinPartLook &Part(const BrowserStyle &s, SkinPart p)
{
	return s.parts[static_cast<int>(p)];
}

const StyleTint &TintOf(const BrowserStyle &s, SkinTint t)
{
	return s.tints[static_cast<int>(t)];
}

void ExpectColor(const PanelColor &c, int r, int g, int b, int a, const std::string &what)
{
	EXPECT_EQ(c.r, r) << what;
	EXPECT_EQ(c.g, g) << what;
	EXPECT_EQ(c.b, b) << what;
	EXPECT_EQ(c.a, a) << what;
}

void ExpectTint(const StyleTint &t, int r, int g, int b, float a, const std::string &what)
{
	EXPECT_EQ(t.r, r) << what;
	EXPECT_EQ(t.g, g) << what;
	EXPECT_EQ(t.b, b) << what;
	EXPECT_EQ(t.a, a) << what;
}

bool SameLook(const BrowserStyle &a, const BrowserStyle &b)
{
	bool same = a.font == b.font && a.titleFont == b.titleFont && a.cornerPercent == b.cornerPercent
		&& a.layout == b.layout && a.listFont == b.listFont && a.rowHeight == b.rowHeight;
	for (int i = 0; i < kSkinParts; ++i)
	{
		const SkinPartLook &x = a.parts[i], &y = b.parts[i];
		same = same && x.text == y.text && x.top.r == y.top.r && x.top.g == y.top.g && x.top.b == y.top.b && x.top.a == y.top.a
			&& x.bottom.r == y.bottom.r && x.bottom.g == y.bottom.g && x.bottom.b == y.bottom.b && x.bottom.a == y.bottom.a;
	}
	for (int i = 0; i < kSkinTints; ++i)
	{
		const StyleTint &x = a.tints[i], &y = b.tints[i];
		same = same && x.r == y.r && x.g == y.g && x.b == y.b && x.a == y.a;
	}
	for (int i = 0; i < kSkinInks; ++i)
		same = same && a.inks[i] == b.inks[i];
	return same;
}

std::string PartPicture(const BrowserStyle &s, SkinPart part)
{
	const StylePicture *p = ComputeSkinPartPicture(s, part);
	return (p != NULL) ? p->name : "";
}

std::string TintPicture(const BrowserStyle &s, SkinTint tint)
{
	const StylePicture *p = ComputeSkinTintPicture(s, tint);
	return (p != NULL) ? p->name : "";
}

TEST(BrowserStyle, AStateBorrowsThePictureOfTheOneItComesFrom)
{
	const BrowserStyle one = Apply("button normal { picture B }");
	EXPECT_EQ("B", PartPicture(one, SkinPart::ButtonNormal));
	EXPECT_EQ("B", PartPicture(one, SkinPart::ButtonWarnHeld));
	EXPECT_EQ("B", PartPicture(one, SkinPart::ButtonJoinHeld));
	EXPECT_EQ("", PartPicture(one, SkinPart::TabNormal));

	const BrowserStyle two = Apply("button normal { picture B } button warnhot { picture W border 3 }");
	EXPECT_EQ("W", PartPicture(two, SkinPart::ButtonWarnHeld));
	EXPECT_EQ(3, ComputeSkinPartPicture(two, SkinPart::ButtonWarnHeld)->bottom);
	EXPECT_EQ("B", PartPicture(two, SkinPart::ButtonWarn));

	// [Doruk-Aksoy] Panels are different surfaces, so none borrows from another.
	EXPECT_EQ("", PartPicture(Apply("panel main { picture P }"), SkinPart::PanelDetail));
}

TEST(BrowserStyle, EveryStateOfAKindReachesItsNormalPicture)
{
	const BrowserStyle s = Apply("tab normal { picture A } button normal { picture A } refresh normal { picture A } field normal { picture A } choice normal { picture A } "
		"option normal { picture A } rowbutton normal { picture A } fold normal { picture A } step normal { picture A } strip fill { picture A }");
	for (int i = static_cast<int>(SkinPart::TabNormal); i < kSkinParts; ++i)
	{
		const SkinPart part = static_cast<SkinPart>(i);
		EXPECT_EQ((part == SkinPart::StripBack) ? "" : "A", PartPicture(s, part)) << i;
	}
}

TEST(BrowserStyle, AFlatColourCanBeAPicture)
{
	const BrowserStyle s = Apply("row { selected picture SEL border 2 4 2 4 tile hover 112233 0.5 } slider { knob picture K } dot { on picture ON off picture OFF }");
	EXPECT_EQ("SEL", TintPicture(s, SkinTint::RowSelected));
	EXPECT_EQ("SEL", TintPicture(s, SkinTint::RowLiveSelected));
	EXPECT_EQ("", TintPicture(s, SkinTint::RowHover));
	EXPECT_EQ("K", TintPicture(s, SkinTint::SliderKnobHot));
	EXPECT_EQ("ON", TintPicture(s, SkinTint::DotLockedOn));
	EXPECT_EQ("OFF", TintPicture(s, SkinTint::DotLockedOff));
	EXPECT_EQ("", TintPicture(s, SkinTint::HostRowLiveSelected));
	const StylePicture &p = *ComputeSkinTintPicture(s, SkinTint::RowSelected);
	EXPECT_TRUE(p.tile);
	EXPECT_EQ(2, p.left);
	EXPECT_EQ(4, p.top);
	EXPECT_EQ(0x11, s.tints[static_cast<int>(SkinTint::RowHover)].r);
	EXPECT_EQ("", TintPicture(Apply("slider { knob picture K knob picture none }"), SkinTint::SliderKnob));

	EXPECT_TRUE(ComputeSkinTintTakesPicture(SkinTint::Glow));
	EXPECT_FALSE(ComputeSkinTintTakesPicture(SkinTint::RuleHeader));
}

TEST(BrowserStyle, TheBackdropTitleIconsLabelsAndSoundsAreSet)
{
	EXPECT_EQ(BackdropFit::Fill, ComputeDefaultBrowserStyle().backdropFit);
	const BrowserStyle s = Apply("backdrop SKY tile title LOGO icon { locked LOCK pinggood PG } label { join \"Enter\" } sound { move \"my/move\" }");
	EXPECT_EQ("SKY", s.backdrop);
	EXPECT_EQ(BackdropFit::Tile, s.backdropFit);
	EXPECT_EQ("LOGO", s.title);
	EXPECT_EQ("LOCK", s.icons[static_cast<int>(SkinIcon::Locked)]);
	EXPECT_EQ("PG", s.icons[static_cast<int>(SkinIcon::PingGood)]);
	EXPECT_EQ("Enter", s.labels[static_cast<int>(SkinLabel::Join)]);
	EXPECT_EQ("CANCEL", s.labels[static_cast<int>(SkinLabel::Cancel)]);
	EXPECT_EQ("my/move", s.sounds[static_cast<int>(SkinSound::Move)]);
	EXPECT_EQ("menu/invalid", s.sounds[static_cast<int>(SkinSound::Refuse)]);

	EXPECT_EQ(BackdropFit::Stretch, Apply("backdrop SKY stretch").backdropFit);
	EXPECT_EQ(BackdropFit::Fill, Apply("backdrop SKY tile backdrop SKY fill").backdropFit);
	EXPECT_EQ("", Apply("backdrop SKY backdrop none").backdrop);
	EXPECT_STREQ("back", ComputeSkinSoundKey(SkinSound::Back));
}

TEST(BrowserStyle, EveryLabelHasWordsAndEveryNameIsItsOwn)
{
	const BrowserStyle s = ComputeDefaultBrowserStyle();
	for (int i = 0; i < kSkinLabels; ++i)
		EXPECT_FALSE(s.labels[i].empty()) << i;
	EXPECT_EQ("MULTIPLAYER", s.labels[static_cast<int>(SkinLabel::Multiplayer)]);
	EXPECT_EQ("REPLACE", s.labels[static_cast<int>(SkinLabel::Replace)]);
	EXPECT_EQ("SERVER", Apply("label { serversettings X }").labels[static_cast<int>(SkinLabel::Server)]);
}

TEST(BrowserStyle, EveryPictureNameIsListedForChecking)
{
	BrowserStyle s = Apply("backdrop A title B icon { locked C } tab lit { picture D } cursor { glow picture E }");
	std::string found;
	for (const std::string *name : ComputeSkinPictureNames(s))
		found += *name;
	EXPECT_EQ("DECAB", found);
	EXPECT_EQ(static_cast<std::size_t>(kSkinParts + kSkinTints + kSkinIcons + 2), ComputeSkinPictureNames(s).size());
}

TEST(BrowserStyle, APictureMistakeIsReported)
{
	struct Case { const char *text; const char *message; };
	const std::initializer_list<Case> cases = {
		{ "tab lit { picture }", "expected picture name" },
		{ "tab lit { picture \"\" }", "empty picture name" },
		{ "tab lit { picture A border x }", "'x' is not a number" },
		{ "tab lit { picture A border 1 2 }", "expected a number" },
		{ "tab lit { picture A border -1 }", "a border must be a whole number of pixels from 0 to 1024" },
		{ "rule { header picture A }", "rule header takes a colour, not a picture" },
		{ "backdrop { }", "expected picture name" },
		{ "title { }", "expected picture name" },
		{ "label { cancel \"\" }", "empty label" },
		{ "label { cancel \"  \" }", "a label cannot be blank" },
		{ "label { bogus X }", "unknown key 'bogus' in label" },
		{ "icon { bogus X }", "unknown key 'bogus' in icon" },
		{ "sound { bogus X }", "unknown key 'bogus' in sound" },
	};
	for (const Case &c : cases)
	{
		BrowserStyle s = ComputeDefaultBrowserStyle();
		StyleLumpError err;
		EXPECT_FALSE(ComputeApplyBrowserStyle(c.text, s, err)) << c.text;
		EXPECT_EQ(err.message, c.message) << c.text;
	}
}

} // namespace

// ---------------------------------------------------------------- the shipped look, against the arithmetic the menu drew with before the table

TEST(BrowserStyle, TabsKeepTheirShippedShades)
{
	const BrowserStyle s = ComputeDefaultBrowserStyle();
	for (int i = 0; i < 3; ++i)
	{
		const bool lit = (i == 2), hot = (i == 1);
		const int base = lit ? 96 : (hot ? 62 : 38);
		const SkinPartLook &p = Part(s, ComputeTabPart(lit, hot));
		ExpectColor(p.top, base, base, base + 24, lit ? 235 : 190, "tab top");
		ExpectColor(p.bottom, base / 2, base / 2, base / 2 + 18, lit ? 245 : 205, "tab bottom");
		EXPECT_EQ(p.text, lit ? "White" : "DarkGray");
	}
}

TEST(BrowserStyle, ButtonsKeepTheirShippedShades)
{
	const BrowserStyle s = ComputeDefaultBrowserStyle();
	for (SkinButton b : { SkinButton::Neutral, SkinButton::Warn, SkinButton::Cool, SkinButton::Go, SkinButton::Join })
	{
		for (int state = 0; state < 3; ++state)
		{
			const bool hot = state > 0, held = state > 1;
			const bool holds = (b == SkinButton::Join || b == SkinButton::Warn);
			const int base = (held && holds) ? 95 : (hot ? 70 : 45);
			const bool warn = b == SkinButton::Warn, cool = b == SkinButton::Cool, go = b == SkinButton::Go;

			const SkinPartLook &p = Part(s, ComputeButtonPart(b, hot, held));
			ExpectColor(p.top, warn ? base + 30 : base, go ? base + 40 : base, cool ? base + 40 : base, 220, "button top");
			ExpectColor(p.bottom, warn ? base + 15 : base / 2, go ? base + 25 : base / 2, cool ? base + 25 : base / 2, 235, "button bottom");
			EXPECT_EQ(p.text, warn ? "Orange" : go ? "Green" : (b == SkinButton::Join || hot) ? "White" : "Gray");
		}
	}
}

TEST(BrowserStyle, HeldWithoutThePointerOnItIsNotHeld)
{
	EXPECT_EQ(ComputeButtonPart(SkinButton::Join, false, true), SkinPart::ButtonJoin);
	EXPECT_EQ(ComputeButtonPart(SkinButton::Warn, false, true), SkinPart::ButtonWarn);
}

TEST(BrowserStyle, FieldsRefreshChoicesAndRowButtonsKeepTheirShippedShades)
{
	const BrowserStyle s = ComputeDefaultBrowserStyle();
	for (int i = 0; i < 3; ++i)
	{
		const int field = (i == 2) ? 30 : ((i == 1) ? 22 : 16);
		const SkinPartLook &f = Part(s, ComputeFieldPart(i == 2, i == 1));
		ExpectColor(f.top, field, field, field + 10, 225, "field top");
		ExpectColor(f.bottom, field + 18, field + 18, field + 30, 210, "field bottom");
		EXPECT_EQ(f.text, "White");

		const int refresh = (i == 2) ? 74 : ((i == 1) ? 62 : 38);
		const SkinPartLook &r = Part(s, ComputeRefreshPart(i == 2, i == 1));
		ExpectColor(r.top, refresh, refresh, refresh + 24, 200, "refresh top");
		ExpectColor(r.bottom, refresh / 2, refresh / 2, refresh / 2 + 18, 215, "refresh bottom");
		EXPECT_EQ(r.text, (i == 2) ? "Gold" : "Gray");

		const int button = (i == 2) ? 16 : ((i == 1) ? 46 : 28);
		const SkinPartLook &b = Part(s, ComputeRowButtonPart(i != 2, i == 1));
		ExpectColor(b.top, button, button, button + 10, 220, "row button top");
		ExpectColor(b.bottom, button / 2, button / 2, button / 2 + 8, 230, "row button bottom");
		EXPECT_EQ(b.text, (i == 2) ? "DarkGray" : ((i == 1) ? "White" : "Gray"));
	}

	for (int i = 0; i < 4; ++i)
	{
		const bool chosen = (i & 2) != 0, hot = (i & 1) != 0;
		const int base = chosen ? (hot ? 62 : 48) : (hot ? 30 : 20);
		const SkinPartLook &c = Part(s, ComputeChoicePart(chosen, hot));
		ExpectColor(c.top, base, base, base + 12, 225, "choice top");
		ExpectColor(c.bottom, base / 2, base / 2, base / 2 + 8, 235, "choice bottom");
		EXPECT_EQ(c.text, chosen ? "White" : "Gray");

		const int lift = hot ? 24 : 0, alpha = chosen ? 235 : 200;
		const SkinPartLook &f = Part(s, ComputeFoldPart(chosen, hot));
		ExpectColor(f.top, 40 + lift, 43 + lift, 58 + lift, alpha, "fold top");
		ExpectColor(f.bottom, 28 + lift, 30 + lift, 42 + lift, alpha, "fold bottom");
	}
}

TEST(BrowserStyle, OptionPillsAndTheirDotsKeepTheirShippedShades)
{
	const BrowserStyle s = ComputeDefaultBrowserStyle();

	ExpectColor(Part(s, ComputeOptionPart(false, false, false)).top, 58, 62, 82, 210, "off");
	ExpectColor(Part(s, ComputeOptionPart(false, true, false)).top, 86, 90, 110, 210, "off hot");
	ExpectColor(Part(s, ComputeOptionPart(false, true, false)).bottom, 68, 72, 88, 210, "off hot");
	ExpectColor(Part(s, ComputeOptionPart(true, true, false)).top, 52, 118, 66, 235, "on");
	ExpectColor(Part(s, ComputeOptionPart(true, true, true)).top, 26, 27, 34, 120, "locked");
	EXPECT_EQ(Part(s, ComputeOptionPart(true, false, true)).text, "DarkGray");

	EXPECT_EQ(ComputeOptionDot(true, false), SkinTint::DotOn);
	EXPECT_EQ(ComputeOptionDot(false, false), SkinTint::DotOff);
	EXPECT_EQ(ComputeOptionDot(true, true), SkinTint::DotLockedOn);
	EXPECT_EQ(ComputeOptionDot(false, true), SkinTint::DotLockedOff);
	ExpectTint(TintOf(s, SkinTint::DotOn), 120, 255, 150, 1.f, "dot");
	ExpectTint(TintOf(s, SkinTint::DotHalo), 90, 235, 120, 60 / 255.f, "halo");
}

TEST(BrowserStyle, PanelsStripAndStepsKeepTheirShippedShades)
{
	const BrowserStyle s = ComputeDefaultBrowserStyle();
	ExpectColor(Part(s, SkinPart::PanelMain).top, 26, 28, 40, 236, "main");
	ExpectColor(Part(s, SkinPart::PanelMain).bottom, 8, 9, 15, 248, "main");
	ExpectColor(Part(s, SkinPart::PanelHost).top, 22, 24, 34, 235, "host");
	ExpectColor(Part(s, SkinPart::PanelDetail).bottom, 0, 0, 0, 205, "detail");
	ExpectColor(Part(s, SkinPart::PanelDialog).top, 30, 32, 46, 246, "dialog");
	ExpectColor(Part(s, SkinPart::PanelPopup).bottom, 12, 13, 20, 250, "popup");
	ExpectColor(Part(s, SkinPart::FieldDialog).bottom, 34, 34, 48, 220, "dialog field");
	ExpectColor(Part(s, SkinPart::StepDisabled).top, 34, 36, 46, 160, "step");
	ExpectColor(Part(s, SkinPart::StripBack).top, 26, 27, 38, 255, "strip");
	ExpectColor(Part(s, SkinPart::StripFill).bottom, 25, 105, 65, 255, "strip fill");
	ExpectColor(Part(s, SkinPart::StripReady).bottom, 140, 95, 20, 255, "strip ready");
	EXPECT_EQ(s.cornerPercent, 100);
}

TEST(BrowserStyle, RowsKeepTheirShippedBands)
{
	const BrowserStyle s = ComputeDefaultBrowserStyle();
	ExpectTint(TintOf(s, ComputeRowTint(false, false, false)), 150, 170, 215, 0.06f, "hover");
	ExpectTint(TintOf(s, ComputeRowTint(true, false, false)), 150, 170, 215, 0.06f, "host hover");
	ExpectTint(TintOf(s, ComputeRowTint(false, false, true)), 120, 150, 220, 0.28f, "selected");
	ExpectTint(TintOf(s, ComputeRowTint(true, false, true)), 60, 70, 96, 0.55f, "host selected");
	ExpectTint(TintOf(s, ComputeRowTint(false, true, false)), 40, 96, 52, 0.28f, "live");
	ExpectTint(TintOf(s, ComputeRowTint(true, true, false)), 40, 96, 52, 0.4f, "host live");
	ExpectTint(TintOf(s, ComputeRowTint(false, true, true)), 40, 96, 52, 0.40f, "live selected");
	ExpectTint(TintOf(s, ComputeRowTint(true, true, true)), 40, 96, 52, 0.55f, "host live selected");
	ExpectTint(TintOf(s, SkinTint::Glow), 190, 225, 255, 1.f, "glow");
	ExpectTint(TintOf(s, SkinTint::RuleHeader), 150, 170, 215, 130 / 255.f, "rule");
}

TEST(BrowserStyle, TextColoursKeepTheirShippedNames)
{
	const BrowserStyle s = ComputeDefaultBrowserStyle();
	struct Case { SkinInk ink; const char *color; };
	const std::initializer_list<Case> cases = {
		{ SkinInk::Bright, "White" }, { SkinInk::Normal, "Gray" }, { SkinInk::Dim, "DarkGray" }, { SkinInk::Heading, "Gold" },
		{ SkinInk::Good, "Green" }, { SkinInk::Warn, "Orange" }, { SkinInk::Bad, "Red" }, { SkinInk::Columns, "DarkGray" },
		{ SkinInk::Server, "White" }, { SkinInk::Live, "Green" }, { SkinInk::Full, "Red" }, { SkinInk::Unjoinable, "DarkGray" },
		{ SkinInk::PingGood, "Green" }, { SkinInk::PingFair, "Gold" }, { SkinInk::PingPoor, "Red" }, { SkinInk::PingUnknown, "DarkGray" },
		{ SkinInk::Prompt, "DarkGray" }, { SkinInk::Loading, "Untranslated" }, { SkinInk::Refused, "Brick" },
		{ SkinInk::Unreachable, "DarkRed" }, { SkinInk::TipTitle, "White" }, { SkinInk::TipText, "Gray" },
	};
	EXPECT_EQ(cases.size(), static_cast<size_t>(kSkinInks));
	for (const Case &c : cases)
		EXPECT_EQ(ComputeSkinInkColor(s, c.ink), c.color) << static_cast<int>(c.ink);
}

// ---------------------------------------------------------------- the lump

TEST(BrowserStyle, ALumpChangesOnlyWhatItNames)
{
	BrowserStyle want = ComputeDefaultBrowserStyle();
	want.font = "ConFont";
	want.titleFont = "BigFont";
	want.cornerPercent = 0;
	SkinPartLook &hot = want.parts[static_cast<int>(SkinPart::ButtonJoinHot)];
	hot.top = { 255, 0, 0, 255 };
	hot.bottom = { 128, 0, 0, 235 };
	hot.text = "Gold";
	want.tints[static_cast<int>(SkinTint::RowSelected)] = { 0, 255, 0, 0.5f };
	want.inks[static_cast<int>(SkinInk::Heading)] = "Blue";

	EXPECT_TRUE(SameLook(Apply("Font ConFont TitleFont \"BigFont\" corners 0\n"
		"BUTTON JoinHot { top FF0000 1 bottom 800000 text Gold }\nrow { selected 00FF00 0.5 }\ntext { heading Blue }"), want));
	EXPECT_TRUE(SameLook(Apply(""), ComputeDefaultBrowserStyle()));
	EXPECT_FALSE(SameLook(Apply("corners 50"), want));
}

TEST(BrowserStyle, AnInkFollowsItsBaseUntilItIsNamed)
{
	const BrowserStyle s = Apply("text { good Blue live Gold }");
	EXPECT_EQ(ComputeSkinInkColor(s, SkinInk::PingGood), "Blue");
	EXPECT_EQ(ComputeSkinInkColor(s, SkinInk::Live), "Gold");
	EXPECT_EQ(ComputeSkinInkColor(s, SkinInk::Good), "Blue");
}

TEST(BrowserStyle, EachMistakeIsReportedAndChangesNothing)
{
	struct Case { const char *text; const char *message; };
	const std::initializer_list<Case> cases = {
		{ "font X bogus", "unknown keyword 'bogus'" },
		{ "corners 101", "corners must be a whole percentage from 0 to 100" },
		{ "tab", "expected a state" },
		{ "layout", "expected a layout" },
		{ "layout wide", "unknown layout 'wide', expected split, stacked or classic" },
		{ "rowheight 11", "rowheight must be a whole number from 12 to 32" },
		{ "rowheight 33", "rowheight must be a whole number from 12 to 32" },
		{ "tab held { }", "unknown tab 'held', expected one of normal, hot, lit" },
		{ "tab lit { glow 1 }", "unknown key 'glow' in tab lit" },
		{ "tab lit { top red }", "'red' is not a colour, expected RRGGBB" },
		{ "tab lit { bottom red }", "'red' is not a colour, expected RRGGBB" },
		{ "panel main { text White }", "unknown key 'text' in panel main" },
		{ "row { bogus 112233 }", "unknown key 'bogus' in row" },
		{ "row { track 112233 }", "unknown key 'track' in row" },
		{ "text { bogus White }", "unknown key 'bogus' in text" },
		{ "corners 50 /* open", "unterminated comment" },
	};
	for (const Case &c : cases)
	{
		BrowserStyle s = ComputeDefaultBrowserStyle();
		StyleLumpError err;
		EXPECT_FALSE(ComputeApplyBrowserStyle(c.text, s, err)) << c.text;
		EXPECT_EQ(err.message, c.message) << c.text;
		EXPECT_TRUE(SameLook(s, ComputeDefaultBrowserStyle())) << c.text;
	}
}

TEST(BrowserStyle, OnlyPartsWithTextTakeATextColour)
{
	EXPECT_FALSE(ComputeSkinPartHasText(SkinPart::PanelMain));
	EXPECT_FALSE(ComputeSkinPartHasText(SkinPart::StripFill));
	EXPECT_TRUE(ComputeSkinPartHasText(SkinPart::ButtonJoin));
}

TEST(BrowserStyle, CornersScaleARadius)
{
	EXPECT_EQ(ComputeStyledRadius(ComputeDefaultBrowserStyle(), 12), 12);
	EXPECT_EQ(ComputeStyledRadius(Apply("corners 50"), 12), 6);
	EXPECT_EQ(ComputeStyledRadius(Apply("corners 0"), 12), 0);
}

TEST(BrowserStyle, AFontFitsUpToTheLimitOrTheGamesOwnHeight)
{
	EXPECT_TRUE(ComputeStyleFontFits(12, 12, 8));
	EXPECT_FALSE(ComputeStyleFontFits(13, 12, 8));
	EXPECT_TRUE(ComputeStyleFontFits(14, 12, 14));
	EXPECT_FALSE(ComputeStyleFontFits(15, 12, 14));
}

TEST(BrowserStyle, ALayoutIsNamedWithItsRows)
{
	EXPECT_EQ(ComputeDefaultBrowserStyle().layout, BrowserLayout::Split);
	const BrowserStyle s = Apply("Layout Stacked listfont ConFont rowheight 20");
	EXPECT_EQ(s.layout, BrowserLayout::Stacked);
	EXPECT_EQ(s.listFont, "ConFont");
	EXPECT_EQ(s.rowHeight, 20);
	EXPECT_EQ(Apply("layout classic layout split").layout, BrowserLayout::Split);
}

TEST(BrowserStyle, ClassicRowsAreInTheBigFontUntilOneIsNamed)
{
	EXPECT_EQ(ComputeListFontName(ComputeDefaultBrowserStyle()), "");
	EXPECT_EQ(ComputeListFontName(Apply("layout stacked")), "");
	EXPECT_EQ(ComputeListFontName(Apply("layout classic")), "BigFont");
	EXPECT_EQ(ComputeListFontName(Apply("listfont ConFont layout classic")), "ConFont");
}

TEST(BrowserStyle, ClassicLeavesOutTheListsPanelsUntilOneIsStyled)
{
	EXPECT_FALSE(ComputeSkinPartHidden(ComputeDefaultBrowserStyle(), SkinPart::PanelMain));
	EXPECT_FALSE(ComputeSkinPartHidden(Apply("layout stacked"), SkinPart::PanelDetail));

	const BrowserStyle classic = Apply("layout classic");
	EXPECT_TRUE(ComputeSkinPartHidden(classic, SkinPart::PanelMain));
	EXPECT_TRUE(ComputeSkinPartHidden(classic, SkinPart::PanelDetail));
	EXPECT_FALSE(ComputeSkinPartHidden(classic, SkinPart::PanelHost));
	EXPECT_FALSE(ComputeSkinPartHidden(classic, SkinPart::PanelDialog));

	for (const char *own : { "top 200000", "top 1A1C29", "top 1A1D28", "top 1A1C28 0.5", "bottom 200000", "picture M_BACK" })
	{
		const BrowserStyle s = Apply((std::string("panel main { ") + own + " } layout classic").c_str());
		EXPECT_FALSE(ComputeSkinPartHidden(s, SkinPart::PanelMain)) << own;
		EXPECT_TRUE(ComputeSkinPartHidden(s, SkinPart::PanelDetail)) << own;
	}
}

TEST(BrowserStyle, ClassicTakesTheMainMenusCursorUntilTheGlowIsStyled)
{
	EXPECT_FALSE(ComputeSkinTakesMenuCursor(ComputeDefaultBrowserStyle()));
	EXPECT_FALSE(ComputeSkinTakesMenuCursor(Apply("layout stacked")));
	EXPECT_TRUE(ComputeSkinTakesMenuCursor(Apply("layout classic")));
	for (const char *own : { "FF0000", "BEFF00", "BEE100", "BEE1FF 0.5", "picture M_CURSOR" })
		EXPECT_FALSE(ComputeSkinTakesMenuCursor(Apply((std::string("layout classic cursor { glow ") + own + " }").c_str()))) << own;
}
