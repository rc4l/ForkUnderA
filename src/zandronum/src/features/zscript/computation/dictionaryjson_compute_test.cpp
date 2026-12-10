// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>
#include "features/zscript/computation/dictionaryjson_compute.h"

using namespace zx::zscript;

TEST(DictionaryJson, WritesAnObjectOfStringsInOrder)
{
	DictionaryPairs pairs = { { "a", "1" }, { "b", "two" } };
	EXPECT_EQ(ComputeDictionaryToJson(pairs), "{\"a\":\"1\",\"b\":\"two\"}");
}

TEST(DictionaryJson, WritesAnEmptyDictionaryAsAnEmptyObject)
{
	EXPECT_EQ(ComputeDictionaryToJson({}), "{}");
}

TEST(DictionaryJson, EscapesQuotesAndBackslashes)
{
	DictionaryPairs pairs = { { "k\"", "v\\" } };
	EXPECT_EQ(ComputeDictionaryToJson(pairs), "{\"k\\\"\":\"v\\\\\"}");
}

TEST(DictionaryJson, ReadsWhatItWrites)
{
	DictionaryPairs pairs = { { "x", "y" }, { "quote\"", "line\nbreak" } };
	DictionaryPairs back;
	std::string error;
	ASSERT_TRUE(ComputeDictionaryFromJson(ComputeDictionaryToJson(pairs), back, error)) << error;
	EXPECT_EQ(back, pairs);
}

TEST(DictionaryJson, RefusesTextThatIsNotJson)
{
	DictionaryPairs back;
	std::string error;
	EXPECT_FALSE(ComputeDictionaryFromJson("{", back, error));
	EXPECT_EQ(error, "Dictionary is expected to be a JSON object.");
}

TEST(DictionaryJson, RefusesJsonThatIsNotAnObject)
{
	DictionaryPairs back;
	std::string error;
	EXPECT_FALSE(ComputeDictionaryFromJson("[1]", back, error));
	EXPECT_EQ(error, "Dictionary is expected to be a JSON object.");
}

TEST(DictionaryJson, RefusesAValueThatIsNotAString)
{
	DictionaryPairs back;
	std::string error;
	EXPECT_FALSE(ComputeDictionaryFromJson("{\"a\":1}", back, error));
	EXPECT_EQ(error, "Dictionary value is expected to be a JSON string.");
}
