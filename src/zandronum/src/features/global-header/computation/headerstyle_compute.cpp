// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "headerstyle_compute.h"

#include <cstddef>
#include <string>
#include <vector>

namespace zx
{

namespace
{

// [Doruk-Aksoy] Space a pill keeps above and below its label, together, in bar units.
const int kLabelAir = 6;

const char *const kTabNames[kHeaderTabCount] = { "mainmenu", "online", "disconnect" };

bool Same(const std::string &a, const char *b)
{
	return ComputeStyleWordsMatch(a, b);
}

PanelColor Rgba(int r, int g, int b, int a)
{
	PanelColor c = { r, g, b, a };
	return c;
}

HeaderPillLook Pill(PanelColor top, PanelColor bottom, const char *text)
{
	HeaderPillLook p;
	p.top = top;
	p.bottom = bottom;
	p.text = text;
	return p;
}

// [Doruk-Aksoy] FUAHEADR's own keywords, writing into one style.
class Parser : public StyleLumpReader
{
public:
	Parser(const std::vector<StyleToken> &tokens, HeaderStyle &style, HeaderStyleError &err)
		: StyleLumpReader(tokens, err), m_Style(style) {}

private:
	bool TopLevel(const std::string &key) override
	{
		if (Same(key, "zoom"))
			return WholeNumber(m_Style.zoomPercent, 50, 400, "zoom must be a whole percentage");
		if (Same(key, "font"))
			return Text(m_Style.font, "font name");
		if (Same(key, "visible"))
			return Bool(m_Style.visible);
		if (Same(key, "bar"))
			return BarBlock();
		if (Same(key, "pill"))
			return PillBlock();
		if (Same(key, "tooltip"))
			return TooltipBlock();
		if (Same(key, "reach"))
			return ReachBlock();
		if (Same(key, "tab"))
			return TabBlock();
		return Fail("unknown keyword '" + key + "'");
	}

	bool BarBlock()
	{
		return Block("bar", [this](const std::string &key) {
			if (Same(key, "top"))
				return Color(m_Style.barTop, true);
			if (Same(key, "bottom"))
				return Color(m_Style.barBottom, true);
			if (Same(key, "edge"))
				return Color(m_Style.edge, true);
			if (Same(key, "picture"))
				return BarPicture();
			return Unknown(key, "bar");
		});
	}

	// [Doruk-Aksoy] `picture NAME [tile|stretch]`, tiled unless it says stretch.
	bool BarPicture()
	{
		if (!Text(m_Style.barPicture, "picture name"))
			return false;
		if (TakeWord("stretch"))
			m_Style.barTile = false;
		else if (TakeWord("tile"))
			m_Style.barTile = true;
		return true;
	}

	bool PillBlock()
	{
		std::string state;
		if (!Word(state, "normal, hot, lit or disabled"))
			return false;

		if (Same(state, "disabled"))
		{
			return Block("pill disabled", [this](const std::string &key) {
				if (Same(key, "text"))
					return Text(m_Style.disabledText, "colour name");
				return Unknown(key, "pill disabled");
			});
		}

		HeaderPillLook *look = Same(state, "normal") ? &m_Style.normal
			: Same(state, "hot") ? &m_Style.hot
			: Same(state, "lit") ? &m_Style.lit
			: NULL;
		if (look == NULL)
			return Fail("unknown pill state '" + state + "', expected normal, hot, lit or disabled");

		const bool ok = Block("pill", [this, look](const std::string &key) {
			if (Same(key, "top"))
				return Color(look->top, true);
			if (Same(key, "bottom"))
				return Color(look->bottom, true);
			if (Same(key, "text"))
				return Text(look->text, "colour name");
			if (Same(key, "left"))
				return Text(look->left, "picture name");
			if (Same(key, "middle"))
				return Text(look->middle, "picture name");
			if (Same(key, "right"))
				return Text(look->right, "picture name");
			return Unknown(key, "pill");
		});
		if (ok && look->middle.empty() && !(look->left.empty() && look->right.empty()))
			return Fail("pill " + state + " has end pictures but no middle");
		return ok;
	}

	bool TooltipBlock()
	{
		return Block("tooltip", [this](const std::string &key) {
			if (Same(key, "font"))
				return Text(m_Style.tipFont, "font name");
			if (Same(key, "back"))
				return Color(m_Style.tipBack, true);
			if (Same(key, "edge"))
				return Color(m_Style.tipEdge, true);
			if (Same(key, "title"))
				return Text(m_Style.tipTitle, "colour name");
			if (Same(key, "text"))
				return Text(m_Style.tipText, "colour name");
			return Unknown(key, "tooltip");
		});
	}

	bool ReachBlock()
	{
		return Block("reach", [this](const std::string &key) {
			if (Same(key, "tint"))
				return Bool(m_Style.reachTint);
			if (Same(key, "online"))
				return Color(m_Style.reachOnline, false);
			if (Same(key, "lan"))
				return Color(m_Style.reachLan, false);
			if (Same(key, "offline"))
				return Color(m_Style.reachOffline, false);
			return Unknown(key, "reach");
		});
	}

	// [rc4l] The name the Disconnect tab had while it also continued a game: its disconnect keys still count, and the rest is read and dropped.
	bool ContinueBlock()
	{
		return Block("tab", [this](const std::string &key) {
			const int tab = static_cast<int>(HeaderTab::Disconnect);
			std::string dropped;
			if (Same(key, "disconnect"))
				return Text(m_Style.labels[tab], "label");
			if (Same(key, "disconnectpicture"))
				return Text(m_Style.pictures[tab].base, "picture name");
			if (Same(key, "label"))
				return Text(dropped, "label");
			if (Same(key, "picture") || Same(key, "picturehot") || Same(key, "picturelit"))
				return Text(dropped, "picture name");
			return Unknown(key, "tab");
		});
	}

	bool TabBlock()
	{
		std::string name;
		if (!Word(name, "mainmenu, online or disconnect"))
			return false;
		if (Same(name, "continue"))
			return ContinueBlock();

		int tab = -1;
		for (int i = 0; i < kHeaderTabCount; ++i)
		{
			if (Same(name, kTabNames[i]))
				tab = i;
		}
		if (tab < 0)
			return Fail("unknown tab '" + name + "', expected mainmenu, online or disconnect");

		return Block("tab", [this, tab](const std::string &key) {
			if (Same(key, "label"))
				return Text(m_Style.labels[tab], "label");
			if (Same(key, "picture"))
				return Text(m_Style.pictures[tab].base, "picture name");
			if (Same(key, "picturehot"))
				return Text(m_Style.pictures[tab].hot, "picture name");
			if (Same(key, "picturelit"))
				return Text(m_Style.pictures[tab].lit, "picture name");
			return Unknown(key, "tab");
		});
	}

	HeaderStyle &m_Style;
};

} // namespace

HeaderStyle ComputeDefaultHeaderStyle()
{
	HeaderStyle s;
	s.visible = true;
	s.zoomPercent = 0;

	s.barTop = Rgba(26, 27, 38, 226);
	s.barBottom = Rgba(12, 12, 19, 240);
	s.edge = Rgba(120, 140, 200, 191);
	s.barTile = true;

	s.normal = Pill(Rgba(38, 38, 62, 190), Rgba(19, 19, 43, 205), "Gray");
	s.hot = Pill(Rgba(62, 62, 86, 190), Rgba(31, 31, 55, 205), "White");
	s.lit = Pill(Rgba(96, 96, 120, 235), Rgba(48, 48, 72, 245), "White");
	s.disabledText = "DarkGray";

	s.tipBack = Rgba(18, 19, 26, 240);
	s.tipEdge = Rgba(120, 130, 165, 140);
	s.tipTitle = "White";
	s.tipText = "Gray";

	s.reachTint = true;
	s.reachOnline = Rgba(46, 160, 72, 255);
	s.reachLan = Rgba(190, 116, 32, 255);
	s.reachOffline = Rgba(74, 74, 80, 255);
	return s;
}

bool ComputeApplyHeaderStyle(const std::string &text, HeaderStyle &style, HeaderStyleError &err)
{
	std::vector<StyleToken> tokens;
	if (!ComputeStyleTokens(text, tokens, err))
		return false;

	HeaderStyle work = style;
	Parser parser(tokens, work, err);
	if (!parser.Run())
		return false;

	style = work;
	return true;
}

HeaderMetrics ComputeStyledHeaderMetrics(const HeaderStyle &style, int contentHeight)
{
	HeaderMetrics m = DefaultHeaderMetrics();
	if (style.zoomPercent > 0)
		m.zoomPercent = style.zoomPercent;

	const int need = contentHeight + kLabelAir;
	if (need > m.tabH)
	{
		m.barH += need - m.tabH;
		m.tabH = need;
	}
	return m;
}

int ComputeStyledMenuClearance(const HeaderStyle &style, const HeaderMetrics &m)
{
	return style.visible ? MenuClearanceY(m) : 0;
}

namespace
{

bool SameColor(const PanelColor &a, const PanelColor &b)
{
	return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

PanelColor WithAlpha(PanelColor c, int alpha)
{
	c.a = alpha;
	return c;
}

} // namespace

MenuPanelLook ComputeHeaderPanelLook(const HeaderStyle &style, const MenuPanelLook &shipped)
{
	MenuPanelLook look = shipped;
	look.text = style.lit.text;

	const HeaderStyle defaults = ComputeDefaultHeaderStyle();
	if (SameColor(style.barTop, defaults.barTop) && SameColor(style.barBottom, defaults.barBottom))
		return look;

	look.top = WithAlpha(style.barTop, shipped.top.a);
	look.bottom = WithAlpha(style.barBottom, shipped.bottom.a);
	return look;
}

void ComputeHeaderPillColors(const HeaderStyle &style, bool lit, bool raised, ReachTint tint,
	PanelColor &top, PanelColor &bottom)
{
	const HeaderPillLook &look = lit ? style.lit : (raised ? style.hot : style.normal);
	top = look.top;
	bottom = look.bottom;

	if (!style.reachTint || tint == ReachTint::Neutral)
		return;

	const PanelColor &c = (tint == ReachTint::Green) ? style.reachOnline
		: (tint == ReachTint::Orange) ? style.reachLan
		: style.reachOffline;

	// [Doruk-Aksoy] A tinted tab that is not current is dimmed rather than recoloured, so the bar still shows where you are.
	const int pct = lit ? 100 : (raised ? 78 : 58);
	top.r = c.r * pct / 100;
	top.g = c.g * pct / 100;
	top.b = c.b * pct / 100;

	bottom.r = top.r / 2;
	bottom.g = top.g / 2;
	bottom.b = top.b / 2 + 12;
}

const std::string &ComputeHeaderPillTextColor(const HeaderStyle &style, bool lit, bool raised, bool enabled)
{
	if (!enabled)
		return style.disabledText;
	if (lit)
		return style.lit.text;
	return raised ? style.hot.text : style.normal.text;
}

std::string ComputeHeaderTabLabel(const HeaderStyle &style, int tab, const std::string &engineLabel)
{
	if (tab < 0 || tab >= kHeaderTabCount)
		return engineLabel;

	return style.labels[tab].empty() ? engineLabel : style.labels[tab];
}

const HeaderPillLook *ComputeHeaderPillPictures(const HeaderStyle &style, bool lit, bool raised)
{
	const HeaderPillLook &look = lit ? style.lit : (raised ? style.hot : style.normal);
	if (!look.middle.empty())
		return &look;
	return style.normal.middle.empty() ? NULL : &style.normal;
}

std::string ComputeHeaderTabSizingPicture(const HeaderStyle &style, int tab)
{
	if (tab < 0 || tab >= kHeaderTabCount)
		return std::string();
	return style.pictures[tab].base;
}

std::string ComputeHeaderTabPicture(const HeaderStyle &style, int tab, bool lit, bool raised)
{
	const std::string base = ComputeHeaderTabSizingPicture(style, tab);
	if (base.empty())
		return base;

	const HeaderTabPictures &p = style.pictures[tab];
	if (lit && !p.lit.empty())
		return p.lit;
	if (raised && !p.hot.empty())
		return p.hot;
	return base;
}

namespace
{

int CapWidth(int w, int h, int pillH)
{
	return (w > 0 && h > 0) ? w * pillH / h : 0;
}

} // namespace

HeaderSlices ComputeHeaderPillSlices(const HeaderRect &r, int leftW, int leftH, int rightW, int rightH)
{
	int capL = CapWidth(leftW, leftH, r.h);
	int capR = CapWidth(rightW, rightH, r.h);

	if (capL + capR > r.w)
	{
		const int total = capL + capR;
		capL = capL * r.w / total;
		capR = r.w - capL;
	}

	HeaderSlices s;
	s.left = HeaderRect(r.x, r.y, capL, r.h);
	s.middle = HeaderRect(r.x + capL, r.y, r.w - capL - capR, r.h);
	s.right = HeaderRect(r.x + r.w - capR, r.y, capR, r.h);
	return s;
}

int ComputeHeaderTileWidth(int texW, int texH, int barH)
{
	if (texW <= 0 || texH <= 0 || barH <= 0)
		return 1;
	const int w = texW * barH / texH;
	return (w > 0) ? w : 1;
}

} // namespace zx
