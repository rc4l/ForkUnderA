// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

#include "features/federated-server-registry/computation/launcherquery_compute.h"

#include <gtest/gtest.h>

#include <vector>

using namespace zx;

namespace
{

// [Kaori-Chani] A query's bytes after its first one, longs little-endian as the browser's byte
// stream writes them.
std::vector<unsigned char> QueryBytes(std::vector<unsigned int> longs,
	std::vector<unsigned char> tail = {})
{
	std::vector<unsigned char> bytes = { 0, 0, 0 };
	for (unsigned int value : longs)
		for (int shift = 0; shift < 32; shift += 8)
			bytes.push_back(static_cast<unsigned char>(value >> shift));
	bytes.insert(bytes.end(), tail.begin(), tail.end());
	return bytes;
}

} // namespace

TEST(ComputeLauncherQuery, ReadsFlagsAndTimeAlone)
{
	const std::vector<unsigned char> bytes = QueryBytes({ 0x00000123u, 0xDEADBEEFu });
	const LauncherQuery query = ComputeLauncherQuery(bytes.data(), bytes.size());
	EXPECT_EQ(0x00000123u, query.flags);
	EXPECT_EQ(0xDEADBEEFu, query.time);
	EXPECT_EQ(0u, query.flags2);
	EXPECT_FALSE(query.segmented);
	EXPECT_EQ(11u, query.consumed);
}

TEST(ComputeLauncherQuery, ReadsExtendedFlagsOnlyWhenAskedFor)
{
	const std::vector<unsigned char> plain = QueryBytes({ 0x1u, 7u, 0x55u });
	const LauncherQuery without = ComputeLauncherQuery(plain.data(), plain.size());
	EXPECT_EQ(0u, without.flags2);
	// [Kaori-Chani] Without SQF_EXTENDED_INFO the long after the time holds the trailing byte,
	// and 0x55 is not 2.
	EXPECT_FALSE(without.segmented);
	EXPECT_EQ(12u, without.consumed);

	const std::vector<unsigned char> extended =
		QueryBytes({ kLauncherQueryExtendedInfo | 0x1u, 7u, 0x55u });
	const LauncherQuery with = ComputeLauncherQuery(extended.data(), extended.size());
	EXPECT_EQ(0x55u, with.flags2);
	EXPECT_FALSE(with.segmented);
	EXPECT_EQ(15u, with.consumed);
}

TEST(ComputeLauncherQuery, TheTrailingByteAsksForSegmentsOnlyWhenItIsTwo)
{
	const std::vector<unsigned char> two =
		QueryBytes({ kLauncherQueryExtendedInfo, 9u, 0x3u }, { kLauncherQuerySegmented });
	const LauncherQuery segmented = ComputeLauncherQuery(two.data(), two.size());
	EXPECT_TRUE(segmented.segmented);
	EXPECT_EQ(16u, segmented.consumed);

	const std::vector<unsigned char> one =
		QueryBytes({ kLauncherQueryExtendedInfo, 9u, 0x3u }, { 1 });
	const LauncherQuery whole = ComputeLauncherQuery(one.data(), one.size());
	EXPECT_FALSE(whole.segmented);
	EXPECT_EQ(16u, whole.consumed);
}

TEST(ComputeLauncherQuery, TheBrowsersOwnQueryReadsAsItWasWritten)
{
	// [Kaori-Chani] browser_QueryServer's layout: challenge, flags with SQF_EXTENDED_INFO, its
	// clock, extended flags, then 2.
	const unsigned int flags = kLauncherQueryExtendedInfo | 0x0007FFFFu, flags2 = 0x0000007Fu;
	const std::vector<unsigned char> bytes =
		QueryBytes({ flags, 123456u, flags2 }, { kLauncherQuerySegmented });
	const LauncherQuery query = ComputeLauncherQuery(bytes.data(), bytes.size());
	EXPECT_EQ(flags, query.flags);
	EXPECT_EQ(123456u, query.time);
	EXPECT_EQ(flags2, query.flags2);
	EXPECT_TRUE(query.segmented);
	EXPECT_EQ(bytes.size(), query.consumed);
}

TEST(ComputeLauncherQuery, ALongPastTheEndReadsMinusOneAsTheByteStreamDoes)
{
	// [Kaori-Chani] A truncated flags long reads -1, which has SQF_EXTENDED_INFO set, so the
	// extended long is read too and also runs out.
	const std::vector<unsigned char> truncated = { 0, 0, 0, 0x12, 0x34 };
	const LauncherQuery query = ComputeLauncherQuery(truncated.data(), truncated.size());
	EXPECT_EQ(0xFFFFFFFFu, query.flags);
	EXPECT_EQ(0xFFFFFFFFu, query.time);
	EXPECT_EQ(0xFFFFFFFFu, query.flags2);
	EXPECT_FALSE(query.segmented);
	EXPECT_EQ(15u, query.consumed);

	const LauncherQuery empty = ComputeLauncherQuery(nullptr, 0);
	EXPECT_EQ(0xFFFFFFFFu, empty.flags);
	EXPECT_EQ(15u, empty.consumed);
}

TEST(ComputeLauncherQuery, AnExtendedLongThatRunsOutLeavesTheRestUnread)
{
	const std::vector<unsigned char> bytes =
		QueryBytes({ kLauncherQueryExtendedInfo, 5u }, { 0xAB, 0xCD });
	const LauncherQuery query = ComputeLauncherQuery(bytes.data(), bytes.size());
	EXPECT_EQ(5u, query.time);
	EXPECT_EQ(0xFFFFFFFFu, query.flags2);
	EXPECT_FALSE(query.segmented);
	EXPECT_EQ(15u, query.consumed);
}
