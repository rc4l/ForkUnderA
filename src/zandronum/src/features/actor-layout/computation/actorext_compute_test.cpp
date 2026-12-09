// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "actorext_compute.h"

#include <gtest/gtest.h>

using namespace zx::actorlayout;

TEST(ActorExt, AnActorOffsetIsNotABlockMember)
{
	EXPECT_FALSE(ComputeIsExtMember(0));
	EXPECT_FALSE(ComputeIsExtMember(1352));
	EXPECT_FALSE(ComputeIsExtMember(kExtMemberBase - 1));
}

TEST(ActorExt, ABlockMemberCodeRoundTripsToItsOffsetInTheBlock)
{
	for (size_t inBlock : { (size_t)0, (size_t)4, (size_t)200 })
	{
		const intptr_t code = ComputeExtMemberCode(inBlock);
		EXPECT_TRUE(ComputeIsExtMember(code));
		EXPECT_EQ(ComputeExtMemberOffset(code), inBlock);
	}
}

// [Doruk-Aksoy] A class value's code is neither an actor's offset nor a block member, and gives back its offset in ZxClassFields.
TEST(ActorExt, AClassMemberCodeRoundTripsAndIsNoBlockMember)
{
	EXPECT_FALSE(ComputeIsClassMember(1352));
	EXPECT_FALSE(ComputeIsClassMember(ComputeExtMemberCode(200)));
	EXPECT_FALSE(ComputeIsClassMember(kClassMemberBase - 1));
	for (size_t inFields : { (size_t)0, (size_t)8, (size_t)96 })
	{
		const intptr_t code = ComputeClassMemberCode(inFields);
		EXPECT_TRUE(ComputeIsClassMember(code));
		EXPECT_FALSE(ComputeIsExtMember(code));
		EXPECT_EQ(ComputeClassMemberOffset(code), inFields);
	}
}
