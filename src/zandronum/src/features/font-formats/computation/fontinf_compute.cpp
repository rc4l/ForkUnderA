// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/font-formats/computation/fontinf_compute.h"

#include <cctype>
#include <cstddef>
#include <cstdlib>
#include <string>

namespace zx { namespace fontformats {

namespace {

enum TokenKind { kEnd, kIdentifier, kInteger, kFloat, kString, kPunct };

struct Token
{
	TokenKind kind;
	std::string text;
};

// [Doruk-Aksoy] font.inf's tokens as UZDoom's scanner splits them: identifiers, numbers with their sign, quoted strings and single marks, past // and /* */ comments.
class Lexer
{
public:
	Lexer(const char *text, size_t length) : p(text), end(text + length) {}

	Token Next()
	{
		SkipBlank();
		if (p >= end) return Token{ kEnd, std::string() };
		const char *start = p;
		const unsigned char c = (unsigned char)*p;
		if (std::isalpha(c) || c == '_')
		{
			while (p < end && (std::isalnum((unsigned char)*p) || *p == '_')) p++;
			return Token{ kIdentifier, std::string(start, p) };
		}
		if (std::isdigit(c) || ((c == '-' || c == '+') && p + 1 < end && std::isdigit((unsigned char)p[1])))
		{
			bool isFloat = false;
			if (!std::isdigit(c)) p++;
			while (p < end && (std::isdigit((unsigned char)*p) || *p == '.'))
			{
				if (*p == '.') isFloat = true;
				p++;
			}
			return Token{ isFloat ? kFloat : kInteger, std::string(start, p) };
		}
		if (c == '"')
		{
			p++;
			const char *body = p;
			while (p < end && *p != '"') p++;
			Token t{ kString, std::string(body, p) };
			if (p < end) p++;
			return t;
		}
		p++;
		return Token{ kPunct, std::string(start, p) };
	}

private:
	void SkipBlank()
	{
		while (p < end)
		{
			if (std::isspace((unsigned char)*p)) p++;
			else if (p + 1 < end && p[0] == '/' && p[1] == '/') { while (p < end && *p != '\n') p++; }
			else if (p + 1 < end && p[0] == '/' && p[1] == '*')
			{
				p += 2;
				while (p + 1 < end && !(p[0] == '*' && p[1] == '/')) p++;
				p = p + 1 < end ? p + 2 : end;
			}
			else return;
		}
	}

	const char *p;
	const char *end;
};

bool Same(const std::string &a, const char *b)
{
	size_t i = 0;
	for (; i < a.size() && b[i] != 0; i++)
	{
		if (std::tolower((unsigned char)a[i]) != std::tolower((unsigned char)b[i])) return false;
	}
	return i == a.size() && b[i] == 0;
}

int Clamp255(int v)
{
	return v < 0 ? 0 : v > 255 ? 255 : v;
}

} // namespace

bool ComputeParseFontInf(const char *text, size_t length, FontInf &out, std::string &error)
{
	Lexer lex(text, length);
	auto integer = [&](const char *key, int &value) {
		const Token t = lex.Next();
		if (t.kind != kInteger) { error = std::string(key) + " needs a whole number"; return false; }
		value = std::atoi(t.text.c_str());
		return true;
	};
	auto real = [&](const char *key, double &value) {
		const Token t = lex.Next();
		if (t.kind != kInteger && t.kind != kFloat) { error = std::string(key) + " needs a number"; return false; }
		value = std::atof(t.text.c_str());
		return true;
	};
	auto comma = [&](const char *key) {
		const Token t = lex.Next();
		if (t.kind != kPunct || t.text != ",") { error = std::string(key) + " needs a comma between its values"; return false; }
		return true;
	};

	for (Token t = lex.Next(); t.kind != kEnd; t = lex.Next())
	{
		if (t.kind != kIdentifier) { error = "expected a key, found '" + t.text + "'"; return false; }
		if (Same(t.text, "Kerning"))
		{
			if (!integer("Kerning", out.kerning)) return false;
		}
		else if (Same(t.text, "Altfont"))
		{
			const Token name = lex.Next();
			if (name.kind == kEnd) { error = "Altfont needs a font name"; return false; }
			out.altFont = name.text;
		}
		else if (Same(t.text, "Scale"))
		{
			if (!real("Scale", out.scaleX)) return false;
			out.scaleY = out.scaleX;
			// [Doruk-Aksoy] A second value, after a comma, is the vertical scale.
			Lexer save = lex;
			const Token next = lex.Next();
			if (next.kind == kPunct && next.text == ",")
			{
				if (!real("Scale", out.scaleY)) return false;
			}
			else lex = save;
		}
		else if (Same(t.text, "SpaceWidth"))
		{
			if (!integer("SpaceWidth", out.spaceWidth)) return false;
		}
		else if (Same(t.text, "FontHeight"))
		{
			if (!integer("FontHeight", out.fontHeight)) return false;
		}
		else if (Same(t.text, "CellSize"))
		{
			if (!integer("CellSize", out.cellWidth) || !comma("CellSize") || !integer("CellSize", out.fontHeight)) return false;
		}
		else if (Same(t.text, "minluminosity"))
		{
			if (!integer("minluminosity", out.minLum)) return false;
			out.minLum = Clamp255(out.minLum);
		}
		else if (Same(t.text, "maxluminosity"))
		{
			if (!integer("maxluminosity", out.maxLum)) return false;
			out.maxLum = Clamp255(out.maxLum);
		}
		else if (Same(t.text, "Translationtype"))
		{
			const Token kind = lex.Next();
			if (kind.kind != kIdentifier) { error = "Translationtype needs console or standard"; return false; }
			if (Same(kind.text, "console")) out.translationType = 1;
			else if (Same(kind.text, "standard")) out.translationType = 0;
			else { error = "Unknown translation type " + kind.text; return false; }
		}
		else if (Same(t.text, "lowercaselatinonly"))
		{
			out.lowercaseLatinOnly = true;
		}
		// [Doruk-Aksoy] UZDoom skips any other key itself, so a value after one fails as the next key.
	}
	return true;
}

}} // namespace zx::fontformats
