// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/net-transport/computation/ownsocket_compute.h"

#include <gtest/gtest.h>

#include <initializer_list>

using namespace zx::nettransport;

namespace
{

SocketAddress V4(unsigned char a, unsigned char b, unsigned char c, unsigned char d, unsigned short port)
{
	SocketAddress out;
	out.ip4[0] = a; out.ip4[1] = b; out.ip4[2] = c; out.ip4[3] = d;
	out.port = port;
	return out;
}

SocketAddress V6(std::initializer_list<unsigned char> tail, unsigned short port)
{
	SocketAddress out;
	out.isIPv6 = true;
	int i = 16 - static_cast<int>(tail.size());
	for (unsigned char byte : tail)
		out.ip6[i++] = byte;
	out.port = port;
	return out;
}

}

TEST(ComputeIsLoopback, TheWholeV4LoopbackBlockV6LoopbackAndMappedV4Loopback)
{
	EXPECT_TRUE(ComputeIsLoopback(V4(127, 0, 0, 1, 0)));
	EXPECT_TRUE(ComputeIsLoopback(V4(127, 8, 9, 10, 0)));
	EXPECT_FALSE(ComputeIsLoopback(V4(192, 168, 1, 165, 0)));
	EXPECT_FALSE(ComputeIsLoopback(V4(0, 0, 0, 0, 0)));
	EXPECT_TRUE(ComputeIsLoopback(V6({ 1 }, 0)));
	EXPECT_TRUE(ComputeIsLoopback(V6({ 0xff, 0xff, 127, 0, 0, 1 }, 0)));
	EXPECT_FALSE(ComputeIsLoopback(V6({ 0xff, 0xff, 192, 168, 1, 165 }, 0)));
	EXPECT_FALSE(ComputeIsLoopback(V6({ 0xfe, 0, 127, 0, 0, 1 }, 0))) << "not the mapped prefix";
	EXPECT_FALSE(ComputeIsLoopback(V6({ 2 }, 0)));
}

// [Doruk-Aksoy] A host's Continue probe queried its own server, whose answer then came back as an unknown challenge and ignored loopback for ten seconds.
TEST(ComputeFromOwnSocket, OurPortFromLoopbackOrFromOurOwnAddressIsOurs)
{
	const SocketAddress local = V4(127, 0, 0, 1, 10878);
	EXPECT_TRUE(ComputeFromOwnSocket(V4(127, 0, 0, 1, 10878), local));
	EXPECT_TRUE(ComputeFromOwnSocket(V6({ 1 }, 10878), local));
	EXPECT_TRUE(ComputeFromOwnSocket(V4(192, 168, 1, 165, 10878), V4(192, 168, 1, 165, 10878))) << "sent to our LAN address";
	EXPECT_TRUE(ComputeFromOwnSocket(V6({ 0x20, 0x01, 0x0d, 0xb8, 0, 0, 0, 1 }, 10878), V6({ 0x20, 0x01, 0x0d, 0xb8, 0, 0, 0, 1 }, 10878)));
}

TEST(ComputeFromOwnSocket, AnotherPortAnotherMachineOrNoBoundPortIsNotOurs)
{
	const SocketAddress local = V4(192, 168, 1, 165, 10878);
	EXPECT_FALSE(ComputeFromOwnSocket(V4(127, 0, 0, 1, 14879), local)) << "a local client on its own port";
	EXPECT_FALSE(ComputeFromOwnSocket(V4(192, 168, 1, 166, 10878), local)) << "another machine on the same port";
	EXPECT_FALSE(ComputeFromOwnSocket(V6({ 0x20, 0x01, 0x0d, 0xb8, 0, 0, 0, 2 }, 10878), V6({ 0x20, 0x01, 0x0d, 0xb8, 0, 0, 0, 1 }, 10878)));
	EXPECT_FALSE(ComputeFromOwnSocket(V6({ 0x20, 0x01, 0x0d, 0xb8, 0, 0, 0, 1 }, 10878), local)) << "a v6 sender against a v4 socket address";
	EXPECT_FALSE(ComputeFromOwnSocket(V4(127, 0, 0, 1, 0), V4(127, 0, 0, 1, 0))) << "a socket with no port";
}
