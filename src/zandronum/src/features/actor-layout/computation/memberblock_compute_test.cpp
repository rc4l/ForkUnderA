// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "memberblock_compute.h"

#include <gtest/gtest.h>

using namespace zx::actorlayout;

namespace {

// [Doruk-Aksoy] An object whose member lives in a shared block until it writes, as an actor's rare fields do.
struct Holder
{
	char own[8];
	char *shared;
};

char *HolderBlock(void *object, bool write)
{
	Holder *h = static_cast<Holder *>(object);
	return write ? h->own : h->shared;
}

} // namespace

TEST(MemberBlock, AMemberWithoutABlockCountsFromTheObject)
{
	Holder h = {};
	EXPECT_EQ(ComputeMemberBase(&h, nullptr, false), reinterpret_cast<char *>(&h));
	EXPECT_EQ(ComputeMemberBase(&h, nullptr, true), reinterpret_cast<char *>(&h));
}

TEST(MemberBlock, AMemberWithABlockCountsFromTheBlockItsLocatorFinds)
{
	char shared[8] = {};
	Holder h = {};
	h.shared = shared;
	EXPECT_EQ(ComputeMemberBase(&h, HolderBlock, false), shared);
	EXPECT_EQ(ComputeMemberBase(&h, HolderBlock, true), h.own);
}
