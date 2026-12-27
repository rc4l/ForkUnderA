// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "gtest/gtest.h"
#include "features/menu-style/computation/stylelump_compute.h"

#include <initializer_list>
#include <string>
#include <vector>

using zx::ComputeStyleTokens;
using zx::ComputeStyleWordsMatch;
using zx::PanelColor;
using zx::StyleLumpError;
using zx::StyleLumpReader;
using zx::StyleTint;
using zx::StyleToken;

namespace
{

// [Doruk-Aksoy] A lump with one keyword per kind of value, so each reader method is driven the way a real parser drives it.
class Probe : public StyleLumpReader
{
public:
	Probe(const std::vector<StyleToken> &tokens, StyleLumpError &err)
		: StyleLumpReader(tokens, err), number(0), whole(0), flag(false), took(false), color(), tint() {}

	double number;
	int whole;
	bool flag;
	bool took;
	std::string text;
	PanelColor color;
	StyleTint tint;

private:
	bool TopLevel(const std::string &key) override
	{
		if (ComputeStyleWordsMatch(key, "number"))
			return Number(number);
		if (ComputeStyleWordsMatch(key, "whole"))
			return WholeNumber(whole, 1, 9, "whole must be a digit");
		if (ComputeStyleWordsMatch(key, "text"))
		{
			if (!Text(text, "label"))
				return false;
			took = TakeWord("loud");
			return true;
		}
		if (ComputeStyleWordsMatch(key, "flag"))
			return Bool(flag);
		if (ComputeStyleWordsMatch(key, "color"))
			return Color(color, true);
		if (ComputeStyleWordsMatch(key, "solid"))
			return Color(color, false);
		if (ComputeStyleWordsMatch(key, "tint"))
			return Tint(tint);
		if (ComputeStyleWordsMatch(key, "block"))
			return Block("block", [this](const std::string &k) { return ComputeStyleWordsMatch(k, "n") ? Number(number) : Unknown(k, "block"); });
		return Fail("no " + key);
	}
};

// [Doruk-Aksoy] Reads `text`, returning whether it parsed, with the probe's values copied to `out`.
bool Read(const std::string &text, StyleLumpError &err, Probe **out = nullptr)
{
	static std::vector<StyleToken> tokens;
	tokens.clear();
	if (!ComputeStyleTokens(text, tokens, err))
		return false;
	Probe *probe = new Probe(tokens, err);
	const bool ok = probe->Run();
	if (out != nullptr)
		*out = probe;
	else
		delete probe;
	return ok;
}

struct Reading
{
	StyleLumpError err;
	Probe *probe;
	bool ok;

	explicit Reading(const std::string &text) : probe(nullptr) { ok = Read(text, err, &probe); }
	~Reading() { delete probe; }
	Reading(const Reading &) = delete;
	Reading &operator=(const Reading &) = delete;
};

} // namespace

TEST(StyleLump, WordsMatchWhateverTheirCaseAndOnlyWhole)
{
	EXPECT_TRUE(ComputeStyleWordsMatch("PaNeL", "panel"));
	EXPECT_TRUE(ComputeStyleWordsMatch("", ""));
	EXPECT_FALSE(ComputeStyleWordsMatch("pan", "panel"));
	EXPECT_FALSE(ComputeStyleWordsMatch("panels", "panel"));
	EXPECT_FALSE(ComputeStyleWordsMatch("panez", "panel"));
}

TEST(StyleLump, TokensSplitOnSpaceAndBracesAndCountLines)
{
	std::vector<StyleToken> t;
	StyleLumpError err;
	ASSERT_TRUE(ComputeStyleTokens("a{b;\"c d\"}// x\n/* y\n */e/f,\tg\r\nh\"i\"j/*k*/l//m", t, err));

	const char *const words[] = { "a", "{", "b", "c d", "}", "e/f", "g", "h", "i", "j", "l" };
	const int lines[] = { 1, 1, 1, 1, 1, 3, 3, 4, 4, 4, 4 };
	ASSERT_EQ(t.size(), sizeof words / sizeof words[0]);
	for (size_t i = 0; i < t.size(); ++i)
	{
		EXPECT_EQ(t[i].text, words[i]) << i;
		EXPECT_EQ(t[i].line, lines[i]) << i;
		EXPECT_EQ(t[i].symbol, i == 1 || i == 4) << i;
	}
}

TEST(StyleLump, AQuotedBraceIsAValue)
{
	std::vector<StyleToken> t;
	StyleLumpError err;
	ASSERT_TRUE(ComputeStyleTokens("\"{\" /", t, err));
	ASSERT_EQ(t.size(), 2u);
	EXPECT_FALSE(t[0].symbol);
	EXPECT_EQ(t[1].text, "/");
}

TEST(StyleLump, UnterminatedCommentsAndStringsFailOnTheLineTheyOpen)
{
	std::vector<StyleToken> t;
	StyleLumpError err;
	EXPECT_FALSE(ComputeStyleTokens("a\n/* b\n", t, err));
	EXPECT_EQ(err.line, 2);
	EXPECT_EQ(err.message, "unterminated comment");

	EXPECT_FALSE(ComputeStyleTokens("\n\n\"b\n", t, err));
	EXPECT_EQ(err.line, 3);
	EXPECT_EQ(err.message, "unterminated string");
}

TEST(StyleLump, EveryKindOfValueIsRead)
{
	const Reading r("number -1.5 whole 7 text \"a b\" LOUD flag on color #102030 0.5 tint 0a0B0c 0.25 block { n 3 }");
	ASSERT_TRUE(r.ok) << r.err.message;
	EXPECT_EQ(r.probe->number, 3);
	EXPECT_EQ(r.probe->whole, 7);
	EXPECT_EQ(r.probe->text, "a b");
	EXPECT_TRUE(r.probe->took);
	EXPECT_TRUE(r.probe->flag);
	EXPECT_EQ(r.probe->color.r, 16);
	EXPECT_EQ(r.probe->color.g, 32);
	EXPECT_EQ(r.probe->color.b, 48);
	EXPECT_EQ(r.probe->color.a, 128);
	EXPECT_EQ(r.probe->tint.r, 10);
	EXPECT_EQ(r.probe->tint.g, 11);
	EXPECT_EQ(r.probe->tint.b, 12);
	EXPECT_EQ(r.probe->tint.a, 0.25f);
}

TEST(StyleLump, AMissingAlphaLeavesTheOneThereWas)
{
	std::vector<StyleToken> t;
	StyleLumpError err;
	ASSERT_TRUE(ComputeStyleTokens("color 010203 tint 040506 color 010203 {", t, err));
	Probe p(t, err);
	p.color.a = 77;
	p.tint.a = 0.5f;
	EXPECT_FALSE(p.Run());
	EXPECT_EQ(p.color.a, 77);
	EXPECT_EQ(p.tint.a, 0.5f);
}

TEST(StyleLump, BooleansAndTheOptionalWord)
{
	EXPECT_TRUE(Reading("flag true").probe->flag);
	EXPECT_FALSE(Reading("flag true flag false").probe->flag);
	EXPECT_FALSE(Reading("flag on flag off").probe->flag);
	EXPECT_FALSE(Reading("text a").probe->took);
	EXPECT_FALSE(Reading("text a flag on").probe->took);
}

TEST(StyleLump, EachMistakeSaysWhatItIsAndWhere)
{
	struct Case { const char *text; int line; const char *message; };
	const std::initializer_list<Case> cases = {
		{ "bogus", 1, "no bogus" },
		{ "\n{", 2, "expected a keyword" },
		{ "number", 1, "expected a number" },
		{ "number {", 1, "expected a number" },
		{ "number 1x", 1, "'1x' is not a number" },
		{ "number \"\"", 1, "'' is not a number" },
		{ "whole x", 1, "'x' is not a number" },
		{ "whole 0", 1, "whole must be a digit from 1 to 9" },
		{ "whole 10", 1, "whole must be a digit from 1 to 9" },
		{ "whole 1.5", 1, "whole must be a digit from 1 to 9" },
		{ "whole nan", 1, "whole must be a digit from 1 to 9" },
		{ "text", 1, "expected label" },
		{ "text \"\"", 1, "empty label" },
		{ "flag", 1, "expected true or false" },
		{ "flag maybe", 1, "'maybe' is not true or false" },
		{ "color", 1, "expected a colour" },
		{ "color \"\"", 1, "'' is not a colour, expected RRGGBB" },
		{ "color 12345", 1, "'12345' is not a colour, expected RRGGBB" },
		{ "color 12345g", 1, "'12345g' is not a colour, expected RRGGBB" },
		{ "color 12345:", 1, "'12345:' is not a colour, expected RRGGBB" },
		{ "color 123456 2", 1, "alpha must be between 0 and 1" },
		{ "solid 123456 0.5", 1, "no 0.5" },
		{ "color 123456 \"\"", 1, "no " },
		{ "tint", 1, "expected a colour" },
		{ "tint 123456 -1", 1, "alpha must be between 0 and 1" },
		{ "block n", 1, "expected '{' after block" },
		{ "block", 1, "expected '{' after block" },
		{ "block {\n n 1\n", 2, "expected a key or '}'" },
		{ "block { {", 1, "expected a key or '}'" },
		{ "block { x 1 }", 1, "unknown key 'x' in block" },
	};
	for (const Case &c : cases)
	{
		StyleLumpError err;
		EXPECT_FALSE(Read(c.text, err)) << c.text;
		EXPECT_EQ(err.line, c.line) << c.text;
		EXPECT_EQ(err.message, c.message) << c.text;
	}
}

TEST(StyleLump, AnEmptyLumpIsFine)
{
	StyleLumpError err;
	EXPECT_EQ(err.line, 0);
	EXPECT_TRUE(Read("", err));
	EXPECT_TRUE(Read(" // nothing\n", err));
}
