// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "headerstyle_compute.h"

#include <cstddef>
#include <cstdlib>
#include <functional>
#include <vector>

namespace zx
{

namespace
{

// [Doruk-Aksoy] Space a pill keeps above and below its label, together, in bar units.
const int kLabelAir = 6;

const char *const kTabNames[kHeaderTabCount] = { "mainmenu", "online", "continue" };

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

char Lower(char c)
{
	return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
}

bool Same(const std::string &a, const char *b)
{
	size_t i = 0;
	for (; i < a.size() && b[i] != '\0'; ++i)
	{
		if (Lower(a[i]) != Lower(b[i]))
			return false;
	}
	return i == a.size() && b[i] == '\0';
}

int HexDigit(char c)
{
	if (c >= '0' && c <= '9')
		return c - '0';
	const char l = Lower(c);
	if (l >= 'a' && l <= 'f')
		return l - 'a' + 10;
	return -1;
}

struct Token
{
	std::string text;
	bool symbol;  // a brace, never a value even when its text matches one
	int line;
};

bool IsSpace(char c)
{
	return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == ';' || c == ',';
}

bool StartsComment(const std::string &s, size_t i)
{
	return s[i] == '/' && i + 1 < s.size() && (s[i + 1] == '/' || s[i + 1] == '*');
}

bool Tokenize(const std::string &s, std::vector<Token> &out, HeaderStyleError &err)
{
	int line = 1;
	size_t i = 0;
	const size_t n = s.size();

	while (i < n)
	{
		const char c = s[i];
		if (IsSpace(c))
		{
			line += (c == '\n');
			++i;
		}
		else if (StartsComment(s, i) && s[i + 1] == '/')
		{
			while (i < n && s[i] != '\n')
				++i;
		}
		else if (StartsComment(s, i))
		{
			const int start = line;
			i += 2;
			while (i + 1 < n && !(s[i] == '*' && s[i + 1] == '/'))
				line += (s[i++] == '\n');
			if (i + 1 >= n)
			{
				err.line = start;
				err.message = "unterminated comment";
				return false;
			}
			i += 2;
		}
		else if (c == '{' || c == '}')
		{
			Token t = { std::string(1, c), true, line };
			out.push_back(t);
			++i;
		}
		else if (c == '"')
		{
			const int start = line;
			size_t j = i + 1;
			while (j < n && s[j] != '"')
				line += (s[j++] == '\n');
			if (j >= n)
			{
				err.line = start;
				err.message = "unterminated string";
				return false;
			}
			Token t = { s.substr(i + 1, j - i - 1), false, start };
			out.push_back(t);
			i = j + 1;
		}
		else
		{
			size_t j = i;
			while (j < n && !IsSpace(s[j]) && s[j] != '{' && s[j] != '}' && s[j] != '"' && !StartsComment(s, j))
				++j;
			Token t = { s.substr(i, j - i), false, line };
			out.push_back(t);
			i = j;
		}
	}
	return true;
}

// [Doruk-Aksoy] A recursive-descent reader over the tokens, writing into one style.
class Parser
{
public:
	Parser(const std::vector<Token> &tokens, HeaderStyle &style, HeaderStyleError &err)
		: m_Tokens(tokens), m_Pos(0), m_Style(style), m_Err(err) {}

	bool Run()
	{
		while (m_Pos < m_Tokens.size())
		{
			std::string key;
			if (!Word(key, "a keyword") || !TopLevel(key))
				return false;
		}
		return true;
	}

private:
	typedef std::function<bool(const std::string &)> KeyHandler;

	int Line() const
	{
		return m_Tokens[(m_Pos < m_Tokens.size()) ? m_Pos : m_Tokens.size() - 1].line;
	}

	bool Fail(const std::string &message)
	{
		m_Err.line = Line();
		m_Err.message = message;
		return false;
	}

	// [Doruk-Aksoy] Consumes the next token when it is the word `w`, so a value can take an optional trailing word.
	bool TakeWord(const char *w)
	{
		if (m_Pos >= m_Tokens.size() || m_Tokens[m_Pos].symbol || !Same(m_Tokens[m_Pos].text, w))
			return false;
		++m_Pos;
		return true;
	}

	bool PeekSymbol(char c) const
	{
		return m_Pos < m_Tokens.size() && m_Tokens[m_Pos].symbol && m_Tokens[m_Pos].text[0] == c;
	}

	// [Doruk-Aksoy] The next token as a value, refusing a brace or the end of the lump.
	bool Word(std::string &out, const char *what)
	{
		if (m_Pos >= m_Tokens.size() || m_Tokens[m_Pos].symbol)
			return Fail(std::string("expected ") + what);
		out = m_Tokens[m_Pos++].text;
		return true;
	}

	// [Doruk-Aksoy] `{ key value ... }`, each key handed to `handler`, which fails on one it does not know.
	bool Block(const char *name, const KeyHandler &handler)
	{
		if (!PeekSymbol('{'))
			return Fail(std::string("expected '{' after ") + name);
		++m_Pos;

		while (!PeekSymbol('}'))
		{
			std::string key;
			if (!Word(key, "a key or '}'"))
				return false;
			if (!handler(key))
				return false;
		}
		++m_Pos;
		return true;
	}

	bool Unknown(const std::string &key, const char *where)
	{
		return Fail("unknown key '" + key + "' in " + where);
	}

	bool Number(double &out)
	{
		std::string text;
		if (!Word(text, "a number"))
			return false;
		char *end = NULL;
		out = strtod(text.c_str(), &end);
		if (text.empty() || *end != '\0')
			return Fail("'" + text + "' is not a number");
		return true;
	}

	bool Text(std::string &out, const char *what)
	{
		if (!Word(out, what))
			return false;
		if (out.empty())
			return Fail(std::string("empty ") + what);
		return true;
	}

	bool Bool(bool &out)
	{
		std::string text;
		if (!Word(text, "true or false"))
			return false;
		if (Same(text, "true") || Same(text, "on"))
			out = true;
		else if (Same(text, "false") || Same(text, "off"))
			out = false;
		else
			return Fail("'" + text + "' is not true or false");
		return true;
	}

	// [Doruk-Aksoy] "RRGGBB" or "#RRGGBB", then an optional alpha from 0 to 1 when `alpha` allows one.
	bool Color(PanelColor &out, bool alpha)
	{
		std::string text;
		if (!Word(text, "a colour"))
			return false;

		const size_t skip = (!text.empty() && text[0] == '#') ? 1 : 0;
		int channels[3] = { 0, 0, 0 };
		bool ok = (text.size() == skip + 6);
		for (size_t i = 0; ok && i < 6; ++i)
		{
			const int d = HexDigit(text[skip + i]);
			ok = (d >= 0);
			channels[i / 2] = channels[i / 2] * 16 + d;
		}
		if (!ok)
			return Fail("'" + text + "' is not a colour, expected RRGGBB");

		out.r = channels[0];
		out.g = channels[1];
		out.b = channels[2];

		if (alpha && NextIsNumber())
		{
			double a = 0;
			Number(a);
			if (!(a >= 0 && a <= 1))
				return Fail("alpha must be between 0 and 1");
			out.a = static_cast<int>(a * 255 + 0.5);
		}
		return true;
	}

	bool NextIsNumber() const
	{
		if (m_Pos >= m_Tokens.size() || m_Tokens[m_Pos].symbol || m_Tokens[m_Pos].text.empty())
			return false;
		char *end = NULL;
		strtod(m_Tokens[m_Pos].text.c_str(), &end);
		return *end == '\0';
	}

	bool TopLevel(const std::string &key)
	{
		if (Same(key, "zoom"))
		{
			double z = 0;
			if (!Number(z))
				return false;
			if (!(z >= 50 && z <= 400) || z != static_cast<int>(z))
				return Fail("zoom must be a whole percentage from 50 to 400");
			m_Style.zoomPercent = static_cast<int>(z);
			return true;
		}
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

	bool TabBlock()
	{
		std::string name;
		if (!Word(name, "mainmenu, online or continue"))
			return false;

		int tab = -1;
		for (int i = 0; i < kHeaderTabCount; ++i)
		{
			if (Same(name, kTabNames[i]))
				tab = i;
		}
		if (tab < 0)
			return Fail("unknown tab '" + name + "', expected mainmenu, online or continue");

		return Block("tab", [this, tab](const std::string &key) {
			if (Same(key, "label"))
				return Text(m_Style.labels[tab], "label");
			const bool bContinue = (tab == static_cast<int>(HeaderTab::Continue));
			if (Same(key, "disconnect") && bContinue)
				return Text(m_Style.disconnectLabel, "label");
			if (Same(key, "picture"))
				return Text(m_Style.pictures[tab].base, "picture name");
			if (Same(key, "picturehot"))
				return Text(m_Style.pictures[tab].hot, "picture name");
			if (Same(key, "picturelit"))
				return Text(m_Style.pictures[tab].lit, "picture name");
			if (Same(key, "disconnectpicture") && bContinue)
				return Text(m_Style.disconnectPicture, "picture name");
			return Unknown(key, "tab");
		});
	}

	const std::vector<Token> &m_Tokens;
	size_t m_Pos;
	HeaderStyle &m_Style;
	HeaderStyleError &m_Err;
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
	std::vector<Token> tokens;
	if (!Tokenize(text, tokens, err))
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

std::string ComputeHeaderTabLabel(const HeaderStyle &style, int tab, bool disconnect, const std::string &engineLabel)
{
	if (tab < 0 || tab >= kHeaderTabCount)
		return engineLabel;

	const std::string &own = (disconnect && tab == static_cast<int>(HeaderTab::Continue))
		? style.disconnectLabel : style.labels[tab];
	return own.empty() ? engineLabel : own;
}

const HeaderPillLook *ComputeHeaderPillPictures(const HeaderStyle &style, bool lit, bool raised)
{
	const HeaderPillLook &look = lit ? style.lit : (raised ? style.hot : style.normal);
	if (!look.middle.empty())
		return &look;
	return style.normal.middle.empty() ? NULL : &style.normal;
}

std::string ComputeHeaderTabSizingPicture(const HeaderStyle &style, int tab, bool disconnect)
{
	if (tab < 0 || tab >= kHeaderTabCount)
		return std::string();
	if (disconnect && tab == static_cast<int>(HeaderTab::Continue))
		return style.disconnectPicture;
	return style.pictures[tab].base;
}

std::string ComputeHeaderTabPicture(const HeaderStyle &style, int tab, bool disconnect, bool lit, bool raised)
{
	const std::string base = ComputeHeaderTabSizingPicture(style, tab, disconnect);

	// [Doruk-Aksoy] The hot and lit pictures belong to the base one, so Disconnect never borrows Continue's.
	if (base.empty() || (disconnect && tab == static_cast<int>(HeaderTab::Continue)))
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
