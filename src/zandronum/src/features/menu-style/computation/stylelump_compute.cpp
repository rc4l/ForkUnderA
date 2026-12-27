// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/menu-style/computation/stylelump_compute.h"

#include <cstddef>
#include <cstdlib>
#include <string>
#include <vector>

namespace zx
{

namespace
{

char Lower(char c)
{
	return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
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

bool IsSpace(char c)
{
	return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == ';' || c == ',';
}

bool StartsComment(const std::string &s, size_t i)
{
	return s[i] == '/' && i + 1 < s.size() && (s[i + 1] == '/' || s[i + 1] == '*');
}

} // namespace

bool ComputeStyleWordsMatch(const std::string &a, const char *b)
{
	size_t i = 0;
	for (; i < a.size() && b[i] != '\0'; ++i)
	{
		if (Lower(a[i]) != Lower(b[i]))
			return false;
	}
	return i == a.size() && b[i] == '\0';
}

bool ComputeStyleTokens(const std::string &s, std::vector<StyleToken> &out, StyleLumpError &err)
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
			StyleToken t = { std::string(1, c), true, line };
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
			StyleToken t = { s.substr(i + 1, j - i - 1), false, start };
			out.push_back(t);
			i = j + 1;
		}
		else
		{
			size_t j = i;
			while (j < n && !IsSpace(s[j]) && s[j] != '{' && s[j] != '}' && s[j] != '"' && !StartsComment(s, j))
				++j;
			StyleToken t = { s.substr(i, j - i), false, line };
			out.push_back(t);
			i = j;
		}
	}
	return true;
}

bool StyleLumpReader::Run()
{
	while (m_Pos < m_Tokens.size())
	{
		std::string key;
		if (!Word(key, "a keyword") || !TopLevel(key))
			return false;
	}
	return true;
}

int StyleLumpReader::Line() const
{
	return m_Tokens[(m_Pos < m_Tokens.size()) ? m_Pos : m_Tokens.size() - 1].line;
}

bool StyleLumpReader::Fail(const std::string &message)
{
	m_Err.line = Line();
	m_Err.message = message;
	return false;
}

bool StyleLumpReader::Unknown(const std::string &key, const std::string &where)
{
	return Fail("unknown key '" + key + "' in " + where);
}

bool StyleLumpReader::TakeWord(const char *w)
{
	if (m_Pos >= m_Tokens.size() || m_Tokens[m_Pos].symbol || !ComputeStyleWordsMatch(m_Tokens[m_Pos].text, w))
		return false;
	++m_Pos;
	return true;
}

bool StyleLumpReader::PeekSymbol(char c) const
{
	return m_Pos < m_Tokens.size() && m_Tokens[m_Pos].symbol && m_Tokens[m_Pos].text[0] == c;
}

bool StyleLumpReader::Word(std::string &out, const char *what)
{
	if (m_Pos >= m_Tokens.size() || m_Tokens[m_Pos].symbol)
		return Fail(std::string("expected ") + what);
	out = m_Tokens[m_Pos++].text;
	return true;
}

bool StyleLumpReader::Block(const std::string &name, const KeyHandler &handler)
{
	if (!PeekSymbol('{'))
		return Fail("expected '{' after " + name);
	++m_Pos;

	while (!PeekSymbol('}'))
	{
		std::string key;
		if (!Word(key, "a key or '}'") || !handler(key))
			return false;
	}
	++m_Pos;
	return true;
}

bool StyleLumpReader::Number(double &out)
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

bool StyleLumpReader::WholeNumber(int &out, int low, int high, const char *what)
{
	double v = 0;
	if (!Number(v))
		return false;
	if (!(v >= low && v <= high) || v != static_cast<int>(v))
		return Fail(std::string(what) + " from " + std::to_string(low) + " to " + std::to_string(high));
	out = static_cast<int>(v);
	return true;
}

bool StyleLumpReader::Text(std::string &out, const char *what)
{
	if (!Word(out, what))
		return false;
	if (out.empty())
		return Fail(std::string("empty ") + what);
	return true;
}

bool StyleLumpReader::Bool(bool &out)
{
	std::string text;
	if (!Word(text, "true or false"))
		return false;
	if (ComputeStyleWordsMatch(text, "true") || ComputeStyleWordsMatch(text, "on"))
		out = true;
	else if (ComputeStyleWordsMatch(text, "false") || ComputeStyleWordsMatch(text, "off"))
		out = false;
	else
		return Fail("'" + text + "' is not true or false");
	return true;
}

bool StyleLumpReader::Channels(int (&out)[3])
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

	for (int i = 0; i < 3; ++i)
		out[i] = channels[i];
	return true;
}

bool StyleLumpReader::NextIsNumber() const
{
	if (m_Pos >= m_Tokens.size() || m_Tokens[m_Pos].symbol || m_Tokens[m_Pos].text.empty())
		return false;
	char *end = NULL;
	strtod(m_Tokens[m_Pos].text.c_str(), &end);
	return *end == '\0';
}

bool StyleLumpReader::OptionalAlpha(double &out, bool &given)
{
	given = NextIsNumber();
	if (!given)
		return true;
	Number(out);
	if (!(out >= 0 && out <= 1))
		return Fail("alpha must be between 0 and 1");
	return true;
}

bool StyleLumpReader::Color(PanelColor &out, bool alpha)
{
	int rgb[3];
	if (!Channels(rgb))
		return false;
	out.r = rgb[0];
	out.g = rgb[1];
	out.b = rgb[2];

	double a = 0;
	bool given = false;
	if (alpha && !OptionalAlpha(a, given))
		return false;
	if (given)
		out.a = static_cast<int>(a * 255 + 0.5);
	return true;
}

bool StyleLumpReader::Tint(StyleTint &out)
{
	int rgb[3];
	double a = 0;
	bool given = false;
	if (!Channels(rgb) || !OptionalAlpha(a, given))
		return false;
	out.r = rgb[0];
	out.g = rgb[1];
	out.b = rgb[2];
	if (given)
		out.a = static_cast<float>(a);
	return true;
}

bool StyleLumpReader::PictureName(std::string &out)
{
	std::string name;
	if (!Text(name, "picture name"))
		return false;
	out = ComputeStyleWordsMatch(name, "none") ? std::string() : name;
	return true;
}

bool StyleLumpReader::Border(StylePicture &out)
{
	const char *const what = "a border must be a whole number of pixels";
	if (!WholeNumber(out.left, 0, 1024, what))
		return false;
	out.top = out.right = out.bottom = out.left;
	if (!NextIsNumber())
		return true;
	return WholeNumber(out.top, 0, 1024, what) && WholeNumber(out.right, 0, 1024, what) && WholeNumber(out.bottom, 0, 1024, what);
}

bool StyleLumpReader::Picture(StylePicture &out)
{
	StylePicture p;
	if (!PictureName(p.name))
		return false;
	if (TakeWord("border") && !Border(p))
		return false;
	if (TakeWord("tile"))
		p.tile = true;
	else
		TakeWord("stretch");
	out = p;
	return true;
}

} // namespace zx
