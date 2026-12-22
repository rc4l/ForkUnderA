// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/fua-caching/computation/acsnames_compute.h"

#include <gtest/gtest.h>

#include <cstddef>
#include <string>

using namespace zx::caching;

// [Doruk-Aksoy] Class and sound names as mods write them, spaces and slashes included, are looked up.
TEST(AcsNameCandidate, NamesAreLookedUp)
{
	EXPECT_TRUE(ComputeAcsNameCandidate("Throttle/WindUp"));
	EXPECT_TRUE(ComputeAcsNameCandidate(" Minigun "));
	EXPECT_TRUE(ComputeAcsNameCandidate("*pain"));
	EXPECT_TRUE(ComputeAcsNameCandidate("x"));
}

// [Doruk-Aksoy] Nothing, an empty string, and messages with line breaks, colour escapes or a delete are not.
TEST(AcsNameCandidate, EmptyStringsAndMessagesAreNot)
{
	EXPECT_FALSE(ComputeAcsNameCandidate(NULL));
	EXPECT_FALSE(ComputeAcsNameCandidate(""));
	EXPECT_FALSE(ComputeAcsNameCandidate("Level up!\nPick a perk"));
	EXPECT_FALSE(ComputeAcsNameCandidate("\x1c" "dRed text"));
	EXPECT_FALSE(ComputeAcsNameCandidate("tab\there"));
	EXPECT_FALSE(ComputeAcsNameCandidate("del\x7f"));
}

// [Doruk-Aksoy] A string as long as the limit is a name; one byte more is a message.
TEST(AcsNameCandidate, LongerThanTheLimitIsAMessage)
{
	const std::string atLimit(kAcsNameMaxLength, 'a');
	EXPECT_TRUE(ComputeAcsNameCandidate(atLimit.c_str()));
	EXPECT_FALSE(ComputeAcsNameCandidate((atLimit + "a").c_str()));
	// [Doruk-Aksoy] High Windows-1252 letters are text, not control characters.
	EXPECT_TRUE(ComputeAcsNameCandidate("Caf\xe9"));
}
