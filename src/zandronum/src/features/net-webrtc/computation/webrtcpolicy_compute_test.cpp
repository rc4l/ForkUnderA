// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>

#include "features/net-webrtc/computation/webrtcpolicy_compute.h"

using namespace zx::webrtc;

TEST(WebRtcPolicy, PutsTheListenerTenThousandAboveTheGamePort)
{
	EXPECT_EQ(20666, ComputeWebRtcPort(10666));
	EXPECT_EQ(65535, ComputeWebRtcPort(55535));
}

TEST(WebRtcPolicy, HasNoListenerPastTheLastPort)
{
	EXPECT_EQ(0, ComputeWebRtcPort(55536));
	EXPECT_EQ(0, ComputeWebRtcPort(0));
}

TEST(WebRtcPolicy, CapsOnlyABrowsersPacketSize)
{
	EXPECT_EQ(1550u, ComputeClientPacketSize(1550, false));
	EXPECT_EQ(1200u, ComputeClientPacketSize(1550, true));
	EXPECT_EQ(1000u, ComputeClientPacketSize(1000, true));
	EXPECT_EQ(1200u, ComputeClientPacketSize(1200, true));
}

TEST(WebRtcPolicy, ReachesANamedRegistryThroughItsHttpsProxy)
{
	EXPECT_EQ("wss://registry.example.net/", ComputeRegistrySocketUrl("registry.example.net", 15300));
}

TEST(WebRtcPolicy, ReachesALocalOrLiteralRegistryOnItsPort)
{
	EXPECT_EQ("ws://localhost:15300/", ComputeRegistrySocketUrl("localhost", 15300));
	EXPECT_EQ("ws://127.0.0.1:15300/", ComputeRegistrySocketUrl("127.0.0.1", 15300));
	EXPECT_EQ("ws://[::1]:15300/", ComputeRegistrySocketUrl("::1", 15300));
	EXPECT_EQ("wss://1host.example/", ComputeRegistrySocketUrl("1host.example", 15300));
	EXPECT_EQ("wss:///", ComputeRegistrySocketUrl("", 15300));
}

TEST(WebRtcPolicy, RelaysOnlyALauncherQueryToAListedServer)
{
	EXPECT_EQ(BrowserRoute::Server, ComputeBrowserRoute(false, true, kLauncherServerChallenge));
	EXPECT_EQ(BrowserRoute::Refuse, ComputeBrowserRoute(false, false, kLauncherServerChallenge));
	EXPECT_EQ(BrowserRoute::Refuse, ComputeBrowserRoute(false, true, kLauncherRegistryChallenge));
}

TEST(WebRtcPolicy, TakesOnlyListQueriesToTheRegistry)
{
	EXPECT_EQ(BrowserRoute::Registry, ComputeBrowserRoute(true, false, kLauncherRegistryChallenge));
	EXPECT_EQ(BrowserRoute::Registry, ComputeBrowserRoute(true, false, kLauncherServerChallenge));
	// [rc4l] An announce, which would list the browser's stand-in address as a server.
	EXPECT_EQ(BrowserRoute::Refuse, ComputeBrowserRoute(true, true, 5660020));
}

TEST(WebRtcPolicy, RoundTripsARelayAddress)
{
	unsigned char ip6[16];
	ComputeRelayAddress(0xDEADBEEFu, ip6);
	EXPECT_EQ(0x01, ip6[0]);
	EXPECT_EQ(0x00, ip6[11]);
	uint32_t connection = 0;
	ASSERT_TRUE(ComputeRelayConnection(ip6, connection));
	EXPECT_EQ(0xDEADBEEFu, connection);
}

TEST(WebRtcPolicy, KnowsARealAddressIsNotARelay)
{
	unsigned char ip6[16] = { 0x20, 0x01, 0x0d, 0xb8 };
	uint32_t connection = 7;
	EXPECT_FALSE(ComputeRelayConnection(ip6, connection));
	EXPECT_EQ(7u, connection);
}

TEST(WebRtcPolicy, TakesTokensUpToTheLimitInAWindow)
{
	RelayWindow window;
	EXPECT_TRUE(ComputeTakeRelayToken(window, 1000, 2, 500));
	EXPECT_TRUE(ComputeTakeRelayToken(window, 1100, 2, 500));
	EXPECT_FALSE(ComputeTakeRelayToken(window, 1499, 2, 500));
	EXPECT_TRUE(ComputeTakeRelayToken(window, 1500, 2, 500));
	EXPECT_EQ(1u, window.used);
}

TEST(WebRtcPolicy, StartsAFreshWindowWhenTheClockGoesBack)
{
	RelayWindow window;
	window.startMs = 5000;
	window.used = 9;
	EXPECT_TRUE(ComputeTakeRelayToken(window, 10, 1, 500));
	EXPECT_EQ(10, window.startMs);
}

TEST(WebRtcPolicy, KnowsANumericAddress)
{
	EXPECT_TRUE(ComputeIsNumericAddress("203.0.113.7:10666"));
	EXPECT_TRUE(ComputeIsNumericAddress("[2001:DB8::a]:10666"));
	EXPECT_FALSE(ComputeIsNumericAddress("example.net:10666"));
	EXPECT_FALSE(ComputeIsNumericAddress("1.2.3.4 "));
	EXPECT_FALSE(ComputeIsNumericAddress(""));
}

TEST(WebRtcPolicy, TrimsAnOffersMdnsCandidates)
{
	const std::string sdp =
		"v=0\r\n"
		"a=candidate:1 1 udp 2122260223 8b1f3c.local 54321 typ host generation 0\r\n"
		"a=candidate:2 1 udp 1686052607 203.0.113.7 54321 typ srflx raddr 0.0.0.0 rport 0\r\n"
		"a=end-of-candidates";
	EXPECT_EQ("v=0\r\n"
		"a=candidate:2 1 udp 1686052607 203.0.113.7 54321 typ srflx raddr 0.0.0.0 rport 0\r\n"
		"a=end-of-candidates", ComputeTrimOffer(sdp));
	EXPECT_EQ("a=x.local \n", ComputeTrimOffer("a=x.local \n"));
}
