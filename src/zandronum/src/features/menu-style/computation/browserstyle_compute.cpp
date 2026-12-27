// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/menu-style/computation/browserstyle_compute.h"

#include <cstddef>
#include <string>
#include <vector>

namespace zx
{

namespace
{

// [Doruk-Aksoy] One filled shape: `KIND STATE` in a lump, its shipped gradient and its text colour, NULL for a shape with no text of its own.
struct PartRow
{
	const char *kind;
	const char *state;
	PanelColor top;
	PanelColor bottom;
	const char *text;
};

const PartRow kParts[] = {
	{ "panel", "main", { 26, 28, 40, 236 }, { 8, 9, 15, 248 }, NULL },
	{ "panel", "host", { 22, 24, 34, 235 }, { 10, 11, 17, 245 }, NULL },
	{ "panel", "detail", { 0, 0, 0, 170 }, { 0, 0, 0, 205 }, NULL },
	{ "panel", "dialog", { 30, 32, 46, 246 }, { 12, 13, 20, 252 }, NULL },
	{ "panel", "popup", { 26, 28, 40, 245 }, { 12, 13, 20, 250 }, NULL },

	{ "tab", "normal", { 38, 38, 62, 190 }, { 19, 19, 37, 205 }, "DarkGray" },
	{ "tab", "hot", { 62, 62, 86, 190 }, { 31, 31, 49, 205 }, "DarkGray" },
	{ "tab", "lit", { 96, 96, 120, 235 }, { 48, 48, 66, 245 }, "White" },

	{ "button", "normal", { 45, 45, 45, 220 }, { 22, 22, 22, 235 }, "Gray" },
	{ "button", "hot", { 70, 70, 70, 220 }, { 35, 35, 35, 235 }, "White" },
	{ "button", "warn", { 75, 45, 45, 220 }, { 60, 22, 22, 235 }, "Orange" },
	{ "button", "warnhot", { 100, 70, 70, 220 }, { 85, 35, 35, 235 }, "Orange" },
	{ "button", "warnheld", { 125, 95, 95, 220 }, { 110, 47, 47, 235 }, "Orange" },
	{ "button", "cool", { 45, 45, 85, 220 }, { 22, 22, 70, 235 }, "Gray" },
	{ "button", "coolhot", { 70, 70, 110, 220 }, { 35, 35, 95, 235 }, "White" },
	{ "button", "go", { 45, 85, 45, 220 }, { 22, 70, 22, 235 }, "Green" },
	{ "button", "gohot", { 70, 110, 70, 220 }, { 35, 95, 35, 235 }, "Green" },
	{ "button", "join", { 45, 45, 45, 220 }, { 22, 22, 22, 235 }, "White" },
	{ "button", "joinhot", { 70, 70, 70, 220 }, { 35, 35, 35, 235 }, "White" },
	{ "button", "joinheld", { 95, 95, 95, 220 }, { 47, 47, 47, 235 }, "White" },

	{ "refresh", "normal", { 38, 38, 62, 200 }, { 19, 19, 37, 215 }, "Gray" },
	{ "refresh", "hot", { 62, 62, 86, 200 }, { 31, 31, 49, 215 }, "Gray" },
	{ "refresh", "busy", { 74, 74, 98, 200 }, { 37, 37, 55, 215 }, "Gold" },

	{ "field", "normal", { 16, 16, 26, 225 }, { 34, 34, 46, 210 }, "White" },
	{ "field", "hot", { 22, 22, 32, 225 }, { 40, 40, 52, 210 }, "White" },
	{ "field", "focus", { 30, 30, 40, 225 }, { 48, 48, 60, 210 }, "White" },
	{ "field", "dialog", { 14, 14, 22, 235 }, { 34, 34, 48, 220 }, "White" },

	{ "choice", "normal", { 20, 20, 32, 225 }, { 10, 10, 18, 235 }, "Gray" },
	{ "choice", "hot", { 30, 30, 42, 225 }, { 15, 15, 23, 235 }, "Gray" },
	{ "choice", "lit", { 48, 48, 60, 225 }, { 24, 24, 32, 235 }, "White" },
	{ "choice", "lithot", { 62, 62, 74, 225 }, { 31, 31, 39, 235 }, "White" },

	{ "option", "normal", { 58, 62, 82, 210 }, { 40, 44, 60, 210 }, "Gray" },
	{ "option", "hot", { 86, 90, 110, 210 }, { 68, 72, 88, 210 }, "Gray" },
	{ "option", "lit", { 52, 118, 66, 235 }, { 34, 82, 46, 235 }, "White" },
	{ "option", "locked", { 26, 27, 34, 120 }, { 22, 23, 30, 120 }, "DarkGray" },

	{ "rowbutton", "normal", { 28, 28, 38, 220 }, { 14, 14, 22, 230 }, "Gray" },
	{ "rowbutton", "hot", { 46, 46, 56, 220 }, { 23, 23, 31, 230 }, "White" },
	{ "rowbutton", "disabled", { 16, 16, 26, 220 }, { 8, 8, 16, 230 }, "DarkGray" },

	{ "fold", "normal", { 40, 43, 58, 200 }, { 28, 30, 42, 200 }, "White" },
	{ "fold", "hot", { 64, 67, 82, 200 }, { 52, 54, 66, 200 }, "White" },
	{ "fold", "open", { 40, 43, 58, 235 }, { 28, 30, 42, 235 }, "White" },
	{ "fold", "openhot", { 64, 67, 82, 235 }, { 52, 54, 66, 235 }, "White" },

	{ "step", "normal", { 62, 68, 90, 225 }, { 44, 48, 66, 225 }, "White" },
	{ "step", "disabled", { 34, 36, 46, 160 }, { 28, 30, 40, 160 }, "DarkGray" },

	{ "strip", "back", { 26, 27, 38, 255 }, { 12, 12, 19, 255 }, NULL },
	{ "strip", "fill", { 70, 200, 120, 255 }, { 25, 105, 65, 255 }, NULL },
	{ "strip", "ready", { 230, 180, 60, 255 }, { 140, 95, 20, 255 }, NULL },
};

// [Doruk-Aksoy] One flat colour: a key of its block.
struct TintRow
{
	const char *block;
	const char *key;
	StyleTint tint;
};

const TintRow kTints[] = {
	{ "shade", "popup", { 0, 0, 0, 0.62f } },
	{ "shade", "picker", { 0, 0, 0, 0.55f } },
	{ "shade", "dialog", { 0, 0, 0, 0.72f } },
	{ "tooltip", "back", { 18, 19, 26, 0.94f } },
	{ "tooltip", "edge", { 120, 130, 165, 0.55f } },
	{ "rule", "header", { 150, 170, 215, 130 / 255.f } },
	{ "rule", "section", { 70, 74, 96, 0.7f } },
	{ "scrollbar", "track", { 120, 140, 180, 0.14f } },
	{ "scrollbar", "thumb", { 170, 190, 230, 0.55f } },
	{ "scrollbar", "hosttrack", { 40, 42, 58, 0.55f } },
	{ "scrollbar", "hostthumb", { 150, 155, 180, 0.9f } },
	{ "row", "hover", { 150, 170, 215, 0.06f } },
	{ "row", "selected", { 120, 150, 220, 0.28f } },
	{ "row", "live", { 40, 96, 52, 0.28f } },
	{ "row", "liveselected", { 40, 96, 52, 0.40f } },
	{ "row", "hostselected", { 60, 70, 96, 0.55f } },
	{ "row", "hostlive", { 40, 96, 52, 0.4f } },
	{ "row", "hostliveselected", { 40, 96, 52, 0.55f } },
	{ "row", "filehover", { 255, 255, 255, 34 / 255.f } },
	{ "row", "fileselected", { 92, 124, 255, 70 / 255.f } },
	{ "typing", "caret", { 235, 235, 245, 0.85f } },
	{ "typing", "selection", { 70, 95, 165, 0.85f } },
	{ "mark", "ring", { 150, 155, 175, 0.9f } },
	{ "mark", "on", { 235, 235, 245, 1.f } },
	{ "mark", "off", { 18, 19, 27, 1.f } },
	{ "dot", "on", { 120, 255, 150, 1.f } },
	{ "dot", "halo", { 90, 235, 120, 60 / 255.f } },
	{ "dot", "off", { 96, 102, 124, 220 / 255.f } },
	{ "dot", "lockedon", { 54, 96, 64, 200 / 255.f } },
	{ "dot", "lockedoff", { 46, 48, 58, 200 / 255.f } },
	{ "slider", "track", { 90, 100, 130, 0.55f } },
	{ "slider", "fill", { 120, 200, 140, 0.85f } },
	{ "slider", "knob", { 190, 205, 235, 1.f } },
	{ "slider", "knobhot", { 235, 240, 255, 1.f } },
	{ "registry", "good", { 80, 200, 80, 0.85f } },
	{ "registry", "warn", { 220, 170, 60, 0.85f } },
	{ "registry", "bad", { 200, 60, 60, 0.85f } },
	{ "registry", "pending", { 110, 110, 110, 0.85f } },
	{ "stripline", "edge", { 120, 140, 200, 0.75f } },
	{ "stripline", "sheen", { 255, 255, 255, 0.16f } },
	{ "stripline", "head", { 190, 255, 215, 0.9f } },
	{ "cursor", "glow", { 190, 225, 255, 1.f } },
};

// [Doruk-Aksoy] One text colour: its shipped name, or NULL with the colour it follows until a lump names one.
struct InkRow
{
	const char *key;
	const char *color;
	SkinInk follows;
};

const InkRow kInks[] = {
	{ "bright", "White", SkinInk::Bright },
	{ "normal", "Gray", SkinInk::Normal },
	{ "dim", "DarkGray", SkinInk::Dim },
	{ "heading", "Gold", SkinInk::Heading },
	{ "good", "Green", SkinInk::Good },
	{ "warn", "Orange", SkinInk::Warn },
	{ "bad", "Red", SkinInk::Bad },
	{ "columns", NULL, SkinInk::Dim },
	{ "server", NULL, SkinInk::Bright },
	{ "live", NULL, SkinInk::Good },
	{ "full", NULL, SkinInk::Bad },
	{ "unjoinable", NULL, SkinInk::Dim },
	{ "pinggood", NULL, SkinInk::Good },
	{ "pingfair", NULL, SkinInk::Heading },
	{ "pingpoor", NULL, SkinInk::Bad },
	{ "pingunknown", NULL, SkinInk::Dim },
	{ "prompt", NULL, SkinInk::Dim },
	{ "loading", "Untranslated", SkinInk::Loading },
	{ "refused", "Brick", SkinInk::Refused },
	{ "unreachable", "DarkRed", SkinInk::Unreachable },
	{ "tiptitle", NULL, SkinInk::Bright },
	{ "tiptext", NULL, SkinInk::Normal },
};

static_assert(sizeof kParts / sizeof kParts[0] == kSkinParts, "every SkinPart has one row, in order");
static_assert(sizeof kTints / sizeof kTints[0] == kSkinTints, "every SkinTint has one row, in order");
static_assert(sizeof kInks / sizeof kInks[0] == kSkinInks, "every SkinInk has one row, in order");

// [Doruk-Aksoy] FUABROWS's own keywords, writing into one style.
class Parser : public StyleLumpReader
{
public:
	Parser(const std::vector<StyleToken> &tokens, BrowserStyle &style, StyleLumpError &err)
		: StyleLumpReader(tokens, err), m_Style(style) {}

private:
	bool TopLevel(const std::string &key) override
	{
		if (ComputeStyleWordsMatch(key, "font"))
			return Text(m_Style.font, "font name");
		if (ComputeStyleWordsMatch(key, "titlefont"))
			return Text(m_Style.titleFont, "font name");
		if (ComputeStyleWordsMatch(key, "corners"))
			return WholeNumber(m_Style.cornerPercent, 0, 100, "corners must be a whole percentage");
		if (ComputeStyleWordsMatch(key, "text"))
			return InkBlock();
		if (HasPartKind(key))
			return PartBlock(key);
		if (HasTintBlock(key))
			return TintBlock(key);
		return Fail("unknown keyword '" + key + "'");
	}

	static bool HasPartKind(const std::string &key)
	{
		for (const PartRow &row : kParts)
		{
			if (ComputeStyleWordsMatch(key, row.kind))
				return true;
		}
		return false;
	}

	static bool HasTintBlock(const std::string &key)
	{
		for (const TintRow &row : kTints)
		{
			if (ComputeStyleWordsMatch(key, row.block))
				return true;
		}
		return false;
	}

	// [Doruk-Aksoy] The part `kind state` names, or -1 with the states there are in `known`.
	static int FindPart(const std::string &kind, const std::string &state, std::string &known)
	{
		for (int i = 0; i < kSkinParts; ++i)
		{
			if (!ComputeStyleWordsMatch(kind, kParts[i].kind))
				continue;
			if (ComputeStyleWordsMatch(state, kParts[i].state))
				return i;
			known += (known.empty() ? "" : ", ") + std::string(kParts[i].state);
		}
		return -1;
	}

	bool PartBlock(const std::string &kind)
	{
		std::string state, known;
		if (!Word(state, "a state"))
			return false;

		const int part = FindPart(kind, state, known);
		if (part < 0)
			return Fail("unknown " + kind + " '" + state + "', expected one of " + known);

		const std::string where = kind + " " + state;
		SkinPartLook &look = m_Style.parts[part];
		return Block(where, [this, part, where, &look](const std::string &key) {
			if (ComputeStyleWordsMatch(key, "top"))
				return Color(look.top, true);
			if (ComputeStyleWordsMatch(key, "bottom"))
				return Color(look.bottom, true);
			if (ComputeStyleWordsMatch(key, "text") && ComputeSkinPartHasText(static_cast<SkinPart>(part)))
				return Text(look.text, "colour name");
			return Unknown(key, where);
		});
	}

	bool TintBlock(const std::string &block)
	{
		return Block(block, [this, block](const std::string &key) {
			for (int i = 0; i < kSkinTints; ++i)
			{
				if (ComputeStyleWordsMatch(block, kTints[i].block) && ComputeStyleWordsMatch(key, kTints[i].key))
					return Tint(m_Style.tints[i]);
			}
			return Unknown(key, block);
		});
	}

	bool InkBlock()
	{
		return Block("text", [this](const std::string &key) {
			for (int i = 0; i < kSkinInks; ++i)
			{
				if (ComputeStyleWordsMatch(key, kInks[i].key))
					return Text(m_Style.inks[i], "colour name");
			}
			return Unknown(key, "text");
		});
	}

	BrowserStyle &m_Style;
};

} // namespace

BrowserStyle ComputeDefaultBrowserStyle()
{
	BrowserStyle s;
	s.cornerPercent = 100;

	for (int i = 0; i < kSkinParts; ++i)
	{
		s.parts[i].top = kParts[i].top;
		s.parts[i].bottom = kParts[i].bottom;
		s.parts[i].text = (kParts[i].text != NULL) ? kParts[i].text : "";
	}
	for (int i = 0; i < kSkinTints; ++i)
		s.tints[i] = kTints[i].tint;
	for (int i = 0; i < kSkinInks; ++i)
		s.inks[i] = (kInks[i].color != NULL) ? kInks[i].color : "";
	return s;
}

bool ComputeApplyBrowserStyle(const std::string &text, BrowserStyle &style, StyleLumpError &err)
{
	std::vector<StyleToken> tokens;
	if (!ComputeStyleTokens(text, tokens, err))
		return false;

	BrowserStyle work = style;
	Parser parser(tokens, work, err);
	if (!parser.Run())
		return false;

	style = work;
	return true;
}

const std::string &ComputeSkinInkColor(const BrowserStyle &style, SkinInk ink)
{
	const std::string &own = style.inks[static_cast<int>(ink)];
	return own.empty() ? style.inks[static_cast<int>(kInks[static_cast<int>(ink)].follows)] : own;
}

bool ComputeSkinPartHasText(SkinPart part)
{
	return kParts[static_cast<int>(part)].text != NULL;
}

int ComputeStyledRadius(const BrowserStyle &style, int radius)
{
	return radius * style.cornerPercent / 100;
}

bool ComputeStyleFontFits(int height, int limit, int shippedHeight)
{
	return height <= ((shippedHeight > limit) ? shippedHeight : limit);
}

SkinPart ComputeButtonPart(SkinButton button, bool hot, bool held)
{
	switch (button)
	{
	case SkinButton::Warn:
		return !hot ? SkinPart::ButtonWarn : (held ? SkinPart::ButtonWarnHeld : SkinPart::ButtonWarnHot);
	case SkinButton::Cool:
		return hot ? SkinPart::ButtonCoolHot : SkinPart::ButtonCool;
	case SkinButton::Go:
		return hot ? SkinPart::ButtonGoHot : SkinPart::ButtonGo;
	case SkinButton::Join:
		return !hot ? SkinPart::ButtonJoin : (held ? SkinPart::ButtonJoinHeld : SkinPart::ButtonJoinHot);
	default:
		return hot ? SkinPart::ButtonHot : SkinPart::ButtonNormal;
	}
}

SkinPart ComputeTabPart(bool lit, bool hot)
{
	return lit ? SkinPart::TabLit : (hot ? SkinPart::TabHot : SkinPart::TabNormal);
}

SkinPart ComputeRefreshPart(bool busy, bool hot)
{
	return busy ? SkinPart::RefreshBusy : (hot ? SkinPart::RefreshHot : SkinPart::RefreshNormal);
}

SkinPart ComputeFieldPart(bool focused, bool hot)
{
	return focused ? SkinPart::FieldFocus : (hot ? SkinPart::FieldHot : SkinPart::FieldNormal);
}

SkinPart ComputeChoicePart(bool chosen, bool hot)
{
	if (chosen)
		return hot ? SkinPart::ChoiceLitHot : SkinPart::ChoiceLit;
	return hot ? SkinPart::ChoiceHot : SkinPart::ChoiceNormal;
}

SkinPart ComputeOptionPart(bool on, bool hot, bool locked)
{
	if (locked)
		return SkinPart::OptionLocked;
	return on ? SkinPart::OptionLit : (hot ? SkinPart::OptionHot : SkinPart::OptionNormal);
}

SkinPart ComputeRowButtonPart(bool enabled, bool hot)
{
	return !enabled ? SkinPart::RowButtonDisabled : (hot ? SkinPart::RowButtonHot : SkinPart::RowButtonNormal);
}

SkinPart ComputeFoldPart(bool open, bool hot)
{
	if (open)
		return hot ? SkinPart::FoldOpenHot : SkinPart::FoldOpen;
	return hot ? SkinPart::FoldHot : SkinPart::FoldNormal;
}

SkinTint ComputeOptionDot(bool on, bool locked)
{
	if (locked)
		return on ? SkinTint::DotLockedOn : SkinTint::DotLockedOff;
	return on ? SkinTint::DotOn : SkinTint::DotOff;
}

SkinTint ComputeRowTint(bool host, bool live, bool selected)
{
	if (live && selected)
		return host ? SkinTint::HostRowLiveSelected : SkinTint::RowLiveSelected;
	if (live)
		return host ? SkinTint::HostRowLive : SkinTint::RowLive;
	if (selected)
		return host ? SkinTint::HostRowSelected : SkinTint::RowSelected;
	return SkinTint::RowHover;
}

} // namespace zx
