// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Tests for scriptwire_compute: each value's bytes, a cut stream refused, and a payload's fields fitted to its cap.
#include <gtest/gtest.h>
#include "scriptwire_compute.h"

using namespace zx::netsnapshot;

static const uint8_t *Bytes(const std::string &s) { return (const uint8_t *)s.data(); }

TEST(ScriptWire, AVarintTakesSevenBitsAByte)
{
	std::string out;
	ComputeWirePutVarint(out, 0);
	ComputeWirePutVarint(out, 127);
	ComputeWirePutVarint(out, 300);
	ComputeWirePutVarint(out, ~0ull);
	EXPECT_EQ(std::string("\x00\x7f\xac\x02", 4), out.substr(0, 4));
	EXPECT_EQ(4u + 10u, out.size());
	size_t at = 0;
	uint64_t v = 1;
	ASSERT_TRUE(ComputeWireGetVarint(Bytes(out), out.size(), at, v)); EXPECT_EQ(0u, v);
	ASSERT_TRUE(ComputeWireGetVarint(Bytes(out), out.size(), at, v)); EXPECT_EQ(127u, v);
	ASSERT_TRUE(ComputeWireGetVarint(Bytes(out), out.size(), at, v)); EXPECT_EQ(300u, v);
	ASSERT_TRUE(ComputeWireGetVarint(Bytes(out), out.size(), at, v)); EXPECT_EQ(~0ull, v);
	EXPECT_EQ(out.size(), at);
}

TEST(ScriptWire, ACutOrEndlessVarintIsRefused)
{
	size_t at = 0;
	uint64_t v = 0;
	const std::string cut("\xac", 1);
	EXPECT_FALSE(ComputeWireGetVarint(Bytes(cut), cut.size(), at, v));
	const std::string endless(11, '\xff');
	at = 0;
	EXPECT_FALSE(ComputeWireGetVarint(Bytes(endless), endless.size(), at, v));
}

TEST(ScriptWire, ZigzagFoldsTheSign)
{
	EXPECT_EQ(0u, ComputeWireZigzag(0));
	EXPECT_EQ(1u, ComputeWireZigzag(-1));
	EXPECT_EQ(2u, ComputeWireZigzag(1));
	EXPECT_EQ(3u, ComputeWireZigzag(-2));
	for (int64_t v : { (int64_t)0, (int64_t)-1, (int64_t)77, (int64_t)-2147483647 - 1, (int64_t)INT64_MAX }) EXPECT_EQ(v, ComputeWireUnzigzag(ComputeWireZigzag(v)));
}

TEST(ScriptWire, AFloatTravelsAsThirtyTwoBits)
{
	std::string out;
	ComputeWirePutFloat(out, 2.5);
	ComputeWirePutFloat(out, 0.1);
	EXPECT_EQ(std::string("\x00\x00\x20\x40", 4), out.substr(0, 4));
	size_t at = 0;
	double v = 0;
	ASSERT_TRUE(ComputeWireGetFloat(Bytes(out), out.size(), at, v)); EXPECT_EQ(2.5, v);
	ASSERT_TRUE(ComputeWireGetFloat(Bytes(out), out.size(), at, v)); EXPECT_EQ((double)0.1f, v);
	EXPECT_FALSE(ComputeWireGetFloat(Bytes(out), out.size(), at, v));
}

TEST(ScriptWire, TextIsCutAtItsCap)
{
	std::string out;
	ComputeWirePutText(out, "hi");
	ComputeWirePutText(out, std::string(300, 'x'));
	EXPECT_EQ(std::string("\x02hi", 3), out.substr(0, 3));
	size_t at = 0;
	std::string t;
	ASSERT_TRUE(ComputeWireGetText(Bytes(out), out.size(), at, t)); EXPECT_EQ("hi", t);
	ASSERT_TRUE(ComputeWireGetText(Bytes(out), out.size(), at, t)); EXPECT_EQ(std::string(SCRIPT_TEXT_MAX, 'x'), t);
	EXPECT_EQ(out.size(), at);
}

TEST(ScriptWire, CutOrOverlongTextIsRefused)
{
	size_t at = 0;
	std::string t;
	const std::string shortText("\x05" "ab", 3);
	EXPECT_FALSE(ComputeWireGetText(Bytes(shortText), shortText.size(), at, t));
	std::string overlong;
	ComputeWirePutVarint(overlong, SCRIPT_TEXT_MAX + 1);
	overlong += std::string(SCRIPT_TEXT_MAX + 1, 'y');
	at = 0;
	EXPECT_FALSE(ComputeWireGetText(Bytes(overlong), overlong.size(), at, t));
	at = 0;
	EXPECT_FALSE(ComputeWireGetText(Bytes(overlong), 0, at, t));
}

TEST(ScriptWire, APayloadCarriesTheFieldsThatFit)
{
	const std::vector<std::string> values = { "A", "BBBB", "CC", "D" };
	uint64_t fitted = 0;
	const std::string all = ComputeScriptPayload(false, 0, 0xF, values, 64, fitted);
	EXPECT_EQ(0xFu, fitted);
	EXPECT_EQ(std::string("\x0f" "ABBBBCCD"), all);
	// [rc4l] Four bytes past the mask: A, then BBBB will not fit beside it, CC does, and D.
	const std::string some = ComputeScriptPayload(false, 0, 0xF, values, 1 + 4, fitted);
	EXPECT_EQ(0xDu, fitted);
	EXPECT_EQ(std::string("\x0d" "ACCD"), some);
	const std::string masked = ComputeScriptPayload(false, 0, 0x2, values, 64, fitted);
	EXPECT_EQ(0x2u, fitted);
	EXPECT_EQ(std::string("\x02" "BBBB"), masked);
}

TEST(ScriptWire, APayloadThatFitsNothingIsEmpty)
{
	uint64_t fitted = 7;
	EXPECT_EQ("", ComputeScriptPayload(false, 0, 0x1, { "TOOLONG" }, 4, fitted));
	EXPECT_EQ(0u, fitted);
	EXPECT_EQ("", ComputeScriptPayload(true, 300, 0x1, { "A" }, 2, fitted));
	EXPECT_EQ("", ComputeScriptPayload(false, 0, 0x2, { "A" }, 64, fitted));
}

TEST(ScriptWire, AnObjectsPayloadLeadsWithItsId)
{
	uint64_t fitted = 0;
	const std::string p = ComputeScriptPayload(true, 300, 0x3, { "x", "y" }, 64, fitted);
	EXPECT_EQ(std::string("\xac\x02\x03xy"), p);
	uint32_t id = 0;
	uint64_t mask = 0;
	size_t at = 0;
	ASSERT_TRUE(ComputeScriptPayloadHead(Bytes(p), p.size(), true, id, mask, at));
	EXPECT_EQ(300u, id);
	EXPECT_EQ(3u, mask);
	EXPECT_EQ(3u, at);
	ASSERT_TRUE(ComputeScriptPayloadHead(Bytes(p), p.size(), false, id, mask, at));
	EXPECT_EQ(0u, id);
	EXPECT_EQ(300u, mask);
}

TEST(ScriptWire, ACutOrWideHeadIsRefused)
{
	uint32_t id = 0;
	uint64_t mask = 0;
	size_t at = 0;
	const std::string cut("\xac", 1);
	EXPECT_FALSE(ComputeScriptPayloadHead(Bytes(cut), cut.size(), true, id, mask, at));
	std::string wide;
	ComputeWirePutVarint(wide, 0x100000000ull);
	ComputeWirePutVarint(wide, 1);
	EXPECT_FALSE(ComputeScriptPayloadHead(Bytes(wide), wide.size(), true, id, mask, at));
	const std::string idOnly("\x05", 1);
	EXPECT_FALSE(ComputeScriptPayloadHead(Bytes(idOnly), idOnly.size(), true, id, mask, at));
}
