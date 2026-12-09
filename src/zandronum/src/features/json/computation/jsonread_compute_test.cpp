// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/json/computation/jsonread_compute.h"

#include <gtest/gtest.h>

#include <cmath>
#include <string>
#include <utility>

using zx::json::ComputeJsonParse;
using zx::json::JsonValue;
using zx::json::kJsonMaxDepth;

namespace {

JsonValue Parse(const std::string &text)
{
	JsonValue v;
	std::string error;
	EXPECT_TRUE(ComputeJsonParse(text, v, error)) << error;
	EXPECT_EQ("", error);
	return v;
}

std::string Refusal(const std::string &text)
{
	JsonValue v;
	std::string error;
	EXPECT_FALSE(ComputeJsonParse(text, v, error)) << text;
	return error;
}

} // namespace

// [Doruk-Aksoy] An ID24 interlevel lump's shape: nested objects and arrays, nulls, numbers and strings, read in order.
TEST(JsonRead, AnInterlevelShapedDocumentReadsWhole)
{
	const JsonValue v = Parse("{\n  \"type\": \"interlevel\",\n  \"version\": \"1.0.0\",\n  \"metadata\": { },\n  \"data\": {\n"
		"    \"music\": \"D_DM2INT\", \"layers\": [ { \"conditions\": null, \"anims\": [ { \"x\": 26, \"y\": -186.5,\n"
		"      \"frames\": [ { \"image\": \"XWIURH0\", \"type\": 2, \"duration\": 0.667 } ] } ] } ], \"flag\": true, \"off\": false\n  }\n}\n");
	ASSERT_EQ(JsonValue::Kind::Object, v.kind);
	EXPECT_EQ("interlevel", v.Find("type")->text);
	EXPECT_EQ(JsonValue::Kind::Object, v.Find("metadata")->kind);
	EXPECT_TRUE(v.Find("metadata")->members.empty());
	const JsonValue *data = v.Find("data");
	ASSERT_NE(nullptr, data);
	EXPECT_EQ(JsonValue::Kind::Null, data->Find("layers")->items[0].Find("conditions")->kind);
	const JsonValue &anim = data->Find("layers")->items[0].Find("anims")->items[0];
	EXPECT_EQ(26, anim.Find("x")->number);
	EXPECT_EQ(-186.5, anim.Find("y")->number);
	EXPECT_NEAR(0.667, anim.Find("frames")->items[0].Find("duration")->number, 1e-12);
	EXPECT_TRUE(data->Find("flag")->boolean);
	EXPECT_EQ(JsonValue::Kind::Bool, data->Find("off")->kind);
	EXPECT_FALSE(data->Find("off")->boolean);
	EXPECT_EQ("music", data->members[0].first);
}

TEST(JsonRead, FindIsNullForAMissingKeyOrANonObjectAndFirstForARepeat)
{
	const JsonValue v = Parse("{\"a\": 1, \"a\": 2}");
	EXPECT_EQ(1, v.Find("a")->number);
	EXPECT_EQ(nullptr, v.Find("b"));
	EXPECT_EQ(nullptr, Parse("[1]").Find("a"));
}

TEST(JsonRead, EmptyContainersAndBareScalarsAreDocuments)
{
	EXPECT_TRUE(Parse("[]").items.empty());
	EXPECT_EQ(JsonValue::Kind::Array, Parse(" [ ] ").kind);
	EXPECT_EQ(JsonValue::Kind::Null, Parse("null").kind);
	EXPECT_EQ("x", Parse("\"x\"").text);
	EXPECT_EQ(3, Parse("[1,2,3]").items.size());
}

TEST(JsonRead, NumbersReadSignFractionAndExponentWithoutTheLocale)
{
	EXPECT_EQ(0, Parse("0").number);
	EXPECT_EQ(-12, Parse("-12").number);
	EXPECT_EQ(0.25, Parse("0.25").number);
	EXPECT_EQ(1500, Parse("1.5e3").number);
	EXPECT_EQ(1500, Parse("1.5E+3").number);
	EXPECT_EQ(0.015, Parse("1.5e-2").number);
	EXPECT_TRUE(std::isinf(Parse("1e99999").number));
}

TEST(JsonRead, StringEscapesAndUnicodeBecomeUtf8)
{
	EXPECT_EQ("\"\\/\b\f\n\r\t", Parse("\"\\\"\\\\\\/\\b\\f\\n\\r\\t\"").text);
	EXPECT_EQ("A", Parse("\"\\u0041\"").text);
	EXPECT_EQ("\xc3\xa9", Parse("\"\\u00e9\"").text);
	EXPECT_EQ("\xe2\x82\xac", Parse("\"\\u20AC\"").text);
	EXPECT_EQ("\xf0\x9f\x98\x80", Parse("\"\\ud83d\\ude00\"").text);
	EXPECT_EQ("\xc3\xa9", Parse("\"\xc3\xa9\"").text);
}

TEST(JsonRead, BrokenStringsAreRefused)
{
	EXPECT_EQ("line 1: a string never ends", Refusal("\"abc"));
	EXPECT_EQ("line 1: a string never ends", Refusal("\"abc\\"));
	EXPECT_EQ("line 1: a control character inside a string", Refusal("\"a\nb\""));
	EXPECT_EQ("line 1: an unknown escape \\x", Refusal("\"\\x\""));
	EXPECT_EQ("line 1: a \\u escape needs four hex digits", Refusal("\"\\u12\""));
	EXPECT_EQ("line 1: a \\u escape needs four hex digits", Refusal("\"\\u12g4\""));
	EXPECT_EQ("line 1: a high surrogate without its low half", Refusal("\"\\ud83d\""));
	EXPECT_EQ("line 1: a high surrogate without its low half", Refusal("\"\\ud83d\\u0041\""));
	EXPECT_EQ("line 1: a \\u escape needs four hex digits", Refusal("\"\\ud83d\\uZZZZ\""));
	EXPECT_EQ("line 1: a low surrogate on its own", Refusal("\"\\ude00\""));
}

TEST(JsonRead, BrokenNumbersAreRefused)
{
	EXPECT_EQ("line 1: a number needs digits", Refusal("-"));
	EXPECT_EQ("line 1: a number with a leading zero", Refusal("012"));
	EXPECT_EQ("line 1: a number's fraction needs digits", Refusal("1."));
	EXPECT_EQ("line 1: a number's exponent needs digits", Refusal("1e"));
	EXPECT_EQ("line 1: a number's exponent needs digits", Refusal("1e+"));
}

TEST(JsonRead, BrokenStructuresAreRefusedWithTheirLine)
{
	EXPECT_EQ("line 1: a value was expected", Refusal(""));
	EXPECT_EQ("line 1: a value was expected", Refusal("[1,"));
	EXPECT_EQ("line 1: unexpected '}'", Refusal("}"));
	EXPECT_EQ("line 1: expected true", Refusal("tru"));
	EXPECT_EQ("line 1: expected false", Refusal("fals"));
	EXPECT_EQ("line 1: expected null", Refusal("nul"));
	EXPECT_EQ("line 1: an array never ends", Refusal("[1"));
	EXPECT_EQ("line 1: expected ',' or ']' in an array", Refusal("[1 2]"));
	EXPECT_EQ("line 1: an object's key must be a string", Refusal("{1: 2}"));
	EXPECT_EQ("line 1: an object's key must be a string", Refusal("{"));
	EXPECT_EQ("line 1: a string never ends", Refusal("{\"a"));
	EXPECT_EQ("line 1: expected ':' after a key", Refusal("{\"a\" 1}"));
	EXPECT_EQ("line 1: expected ':' after a key", Refusal("{\"a\""));
	EXPECT_EQ("line 1: a value was expected", Refusal("{\"a\":"));
	EXPECT_EQ("line 1: an object never ends", Refusal("{\"a\": 1"));
	EXPECT_EQ("line 1: expected ',' or '}' in an object", Refusal("{\"a\": 1 \"b\": 2}"));
	EXPECT_EQ("line 3: text after the document", Refusal("{}\n\n x"));
	EXPECT_EQ("line 2: unexpected '}'", Refusal("[\n}"));
}

// [Doruk-Aksoy] A hostile lump nested thousands deep is refused rather than recursing until the stack runs out.
TEST(JsonRead, NestingPastTheLimitIsRefused)
{
	EXPECT_EQ(JsonValue::Kind::Array, Parse(std::string(kJsonMaxDepth, '[') + std::string(kJsonMaxDepth, ']')).kind);
	EXPECT_EQ("line 1: nested too deep", Refusal(std::string(kJsonMaxDepth + 1, '[') + std::string(kJsonMaxDepth + 1, ']')));
	EXPECT_EQ("line 1: nested too deep", Refusal(std::string(5000, '[')));
	EXPECT_EQ("line 1: nested too deep", Refusal(std::string(kJsonMaxDepth, '[') + "{}" + std::string(kJsonMaxDepth, ']')));
}

TEST(JsonRead, AFailedReadLeavesNoStaleError)
{
	JsonValue v;
	std::string error = "old";
	EXPECT_TRUE(ComputeJsonParse("[1]", v, error));
	EXPECT_EQ("", error);
	EXPECT_FALSE(ComputeJsonParse("[1", v, error));
	EXPECT_TRUE(ComputeJsonParse("{}", v, error));
	EXPECT_EQ(JsonValue::Kind::Object, v.kind);
	EXPECT_TRUE(v.items.empty());
}

TEST(JsonRead, TheMemberGettersFallBackOnAMissingOrMistypedMember)
{
	JsonValue v;
	std::string error;
	ASSERT_TRUE(ComputeJsonParse("{\"s\":\"x\",\"n\":2.5,\"a\":[1],\"z\":null}", v, error));
	EXPECT_EQ("x", ComputeJsonString(v, "s"));
	EXPECT_EQ("", ComputeJsonString(v, "n"));
	EXPECT_EQ("", ComputeJsonString(v, "missing"));
	EXPECT_DOUBLE_EQ(2.5, ComputeJsonNumber(v, "n"));
	EXPECT_DOUBLE_EQ(0, ComputeJsonNumber(v, "s"));
	EXPECT_DOUBLE_EQ(0, ComputeJsonNumber(v, "missing"));
	ASSERT_NE(nullptr, ComputeJsonArray(v, "a"));
	EXPECT_EQ(1u, ComputeJsonArray(v, "a")->items.size());
	EXPECT_EQ(nullptr, ComputeJsonArray(v, "z"));
	EXPECT_EQ(nullptr, ComputeJsonArray(v, "missing"));
}

TEST(JsonRead, TheBoolNumberAndAbsentGettersTellAMissingMemberFromAGivenOne)
{
	JsonValue v;
	std::string error;
	ASSERT_TRUE(ComputeJsonParse("{\"t\":true,\"f\":false,\"n\":3,\"s\":\"x\",\"z\":null}", v, error));
	EXPECT_TRUE(ComputeJsonBool(v, "t", false));
	EXPECT_FALSE(ComputeJsonBool(v, "f", true));
	EXPECT_TRUE(ComputeJsonBool(v, "n", true));
	EXPECT_FALSE(ComputeJsonBool(v, "missing", false));
	double out = -1;
	EXPECT_TRUE(ComputeJsonHasNumber(v, "n", out));
	EXPECT_DOUBLE_EQ(3, out);
	EXPECT_FALSE(ComputeJsonHasNumber(v, "s", out));
	EXPECT_FALSE(ComputeJsonHasNumber(v, "missing", out));
	EXPECT_DOUBLE_EQ(3, out);
	EXPECT_TRUE(ComputeJsonAbsent(v, "z"));
	EXPECT_TRUE(ComputeJsonAbsent(v, "missing"));
	EXPECT_FALSE(ComputeJsonAbsent(v, "f"));
}

TEST(JsonRead, ALumpsDataComesOnlyWithItsTypeAndAVersionOne)
{
	JsonValue v;
	std::string error;
	auto data = [&](const char *text) { EXPECT_TRUE(ComputeJsonParse(text, v, error)); return ComputeJsonLumpData(v, "finale"); };
	EXPECT_NE(nullptr, data("{\"type\":\"finale\",\"version\":\"1.0.0\",\"data\":{}}"));
	EXPECT_NE(nullptr, data("{\"type\":\"finale\",\"version\":\"1.2.0\",\"data\":{}}"));
	EXPECT_EQ(nullptr, data("{\"type\":\"skydefs\",\"version\":\"1.0.0\",\"data\":{}}"));
	EXPECT_EQ(nullptr, data("{\"type\":\"finale\",\"version\":\"2.0.0\",\"data\":{}}"));
	EXPECT_EQ(nullptr, data("{\"type\":\"finale\",\"data\":{}}"));
	EXPECT_EQ(nullptr, data("{\"type\":\"finale\",\"version\":\"1.0.0\",\"data\":[]}"));
	EXPECT_EQ(nullptr, data("{\"type\":\"finale\",\"version\":\"1.0.0\"}"));
}

TEST(JsonRead, AValueCopiesAndMovesWithItsMembers)
{
	JsonValue v;
	std::string error;
	ASSERT_TRUE(ComputeJsonParse("{\"a\":[1,2],\"b\":\"x\"}", v, error));
	JsonValue copy(v);
	JsonValue assigned;
	assigned = copy;
	JsonValue moved(std::move(copy));
	JsonValue moveAssigned;
	moveAssigned = std::move(assigned);
	ASSERT_NE(nullptr, moved.Find("a"));
	EXPECT_EQ(2u, moved.Find("a")->items.size());
	ASSERT_NE(nullptr, moveAssigned.Find("b"));
	EXPECT_EQ("x", moveAssigned.Find("b")->text);
	EXPECT_EQ(2u, v.members.size());
}
