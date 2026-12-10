// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Tests for netschema_compute: merged audiences, FUANET's rules and their problems, and the schema hash.
#include <gtest/gtest.h>
#include "netschema_compute.h"

using namespace zs;

TEST(NetSchema, AReadByEveryoneOutweighsAnOwnersRead)
{
	EXPECT_EQ(NetAudience_All, ComputeNetAudienceMerge(NetAudience_Owner, NetAudience_All));
	EXPECT_EQ(NetAudience_All, ComputeNetAudienceMerge(NetAudience_All, NetAudience_Owner));
	EXPECT_EQ(NetAudience_Owner, ComputeNetAudienceMerge(NetAudience_Owner, NetAudience_Owner));
	EXPECT_EQ(NetAudience_Owner, ComputeNetAudienceMerge(NetAudience_None, NetAudience_Owner));
}

TEST(NetSchema, ALumpGivesAFieldItsAudience)
{
	std::vector<std::string> problems;
	const auto rules = ComputeNetFieldRules("// rules\nMyPawn.secret owner\n\n  Marker.count ALL // shown\nMarker.debug none\r\n", problems);
	EXPECT_TRUE(problems.empty());
	ASSERT_EQ(3u, rules.size());
	EXPECT_EQ("MyPawn", rules[0].cls);
	EXPECT_EQ("secret", rules[0].field);
	EXPECT_EQ(NetAudience_Owner, rules[0].audience);
	EXPECT_EQ(NetAudience_All, rules[1].audience);
	EXPECT_EQ("debug", rules[2].field);
	EXPECT_EQ(NetAudience_None, rules[2].audience);
}

TEST(NetSchema, ALineItCannotReadIsAProblem)
{
	std::vector<std::string> problems;
	const auto rules = ComputeNetFieldRules("NoDot owner\nA.b sometimes\n.b all\nA. all\nA.b\nA.b all extra\nOk.f owner\n", problems);
	ASSERT_EQ(1u, rules.size());
	EXPECT_EQ("Ok", rules[0].cls);
	ASSERT_EQ(6u, problems.size());
	EXPECT_EQ("line 1: NoDot owner", problems[0]);
	EXPECT_EQ("line 6: A.b all extra", problems[5]);
}

TEST(NetSchema, TheHashIgnoresOrderAndCaseButNotContent)
{
	EXPECT_EQ(0u, ComputeNetSchemaHash({}));
	const uint32_t a = ComputeNetSchemaHash({ "Pawn.secret int owner", "Marker.count int all" });
	EXPECT_EQ(a, ComputeNetSchemaHash({ "marker.count int all", "Pawn.Secret int owner" }));
	EXPECT_NE(a, ComputeNetSchemaHash({ "Pawn.secret int all", "Marker.count int all" }));
	EXPECT_NE(0u, a);
}
