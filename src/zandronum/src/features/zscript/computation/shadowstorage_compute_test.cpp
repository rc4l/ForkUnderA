// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>
#include "features/zscript/computation/shadowstorage_compute.h"

using zs::ComputeShadowStorage;

TEST(ShadowStorage, AKnownTypeKeepsItsSizeAndAlignment)
{
	const auto s = ComputeShadowStorage(216, 8);
	EXPECT_EQ(216u, s.Size);
	EXPECT_EQ(8u, s.Align);
	EXPECT_FALSE(s.EmptyArrayView);
}

TEST(ShadowStorage, AnEmptyTypeStillGetsAByte)
{
	const auto s = ComputeShadowStorage(0, 0);
	EXPECT_EQ(1u, s.Size);
	EXPECT_EQ(1u, s.Align);
	EXPECT_FALSE(s.EmptyArrayView);
}

TEST(ShadowStorage, ANativeArrayViewBecomesAPointerToAnEmptyArray)
{
	const auto s = ComputeShadowStorage(~0u, ~0u);
	EXPECT_EQ(sizeof(void *), s.Size);
	EXPECT_EQ(alignof(void *), s.Align);
	EXPECT_TRUE(s.EmptyArrayView);
}
