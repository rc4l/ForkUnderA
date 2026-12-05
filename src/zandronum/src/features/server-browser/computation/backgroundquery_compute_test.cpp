// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/server-browser/computation/backgroundquery_compute.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>

namespace {

// [Doruk-Aksoy] An IPv4 address as a socket holds it, in network byte order.
uint32_t InAddr(unsigned char a, unsigned char b, unsigned char c, unsigned char d)
{
	const unsigned char bytes[4] = { a, b, c, d };
	uint32_t v;
	std::memcpy(&v, bytes, sizeof v);
	return v;
}

} // namespace

TEST(BackgroundRegistryQuery, ASinglePlayerOnEveryInterfaceAsks)
{
	EXPECT_TRUE(zx::ComputeBackgroundRegistryQuery(true, false, 0));
	EXPECT_TRUE(zx::ComputeBackgroundRegistryQuery(true, false, InAddr(192, 168, 1, 20)));
}

TEST(BackgroundRegistryQuery, AServerClientOrOfflineLaunchDoesNotAsk)
{
	EXPECT_FALSE(zx::ComputeBackgroundRegistryQuery(false, false, 0));
	EXPECT_FALSE(zx::ComputeBackgroundRegistryQuery(true, true, 0));
}

// [Doruk-Aksoy] The harness's -useip 127.0.0.1 launches printed Linux's EINVAL and EAFNOSUPPORT for each registry onto the pictures they took.
TEST(BackgroundRegistryQuery, ASocketBoundToLoopbackDoesNotAsk)
{
	EXPECT_FALSE(zx::ComputeBackgroundRegistryQuery(true, false, InAddr(127, 0, 0, 1)));
	EXPECT_FALSE(zx::ComputeBackgroundRegistryQuery(true, false, InAddr(127, 1, 2, 3)));
	EXPECT_TRUE(zx::ComputeBackgroundRegistryQuery(true, false, InAddr(1, 0, 0, 127)));
}
