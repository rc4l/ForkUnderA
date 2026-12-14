// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>

#include "features/net-webrtc/computation/webrtcpolicy_compute.h"

#include <cstring>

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
	EXPECT_EQ("wss://registry.example.net/", ComputeRegistrySocketUrl("registry.example.net", 15300, false));
	EXPECT_EQ("wss://registry.example.net/", ComputeRegistrySocketUrl("registry.example.net", 15300, true));
}

TEST(WebRtcPolicy, ReachesALocalOrLiteralRegistryOnItsPort)
{
	EXPECT_EQ("ws://localhost:15300/", ComputeRegistrySocketUrl("localhost", 15300, false));
	EXPECT_EQ("ws://127.0.0.1:15300/", ComputeRegistrySocketUrl("127.0.0.1", 15300, false));
	EXPECT_EQ("ws://[::1]:15300/", ComputeRegistrySocketUrl("::1", 15300, false));
	EXPECT_EQ("wss://1host.example/", ComputeRegistrySocketUrl("1host.example", 15300, false));
	EXPECT_EQ("wss:///", ComputeRegistrySocketUrl("", 15300, false));
}

TEST(WebRtcPolicy, OpensNoPlainSocketToAnotherMachineFromAnHttpsPage)
{
	EXPECT_EQ("", ComputeRegistrySocketUrl("203.0.113.7", 15300, true));
	EXPECT_EQ("", ComputeRegistrySocketUrl("2001:db8::1", 15300, true));
	EXPECT_EQ("ws://203.0.113.7:15300/", ComputeRegistrySocketUrl("203.0.113.7", 15300, false));
	EXPECT_EQ("ws://localhost:15300/", ComputeRegistrySocketUrl("localhost", 15300, true));
	EXPECT_EQ("ws://127.0.0.2:15300/", ComputeRegistrySocketUrl("127.0.0.2", 15300, true));
	EXPECT_EQ("ws://[::1]:15300/", ComputeRegistrySocketUrl("::1", 15300, true));
}

TEST(WebRtcPolicy, BracketsOnlyABareIPv6Host)
{
	EXPECT_EQ("[2001:db8::1]", ComputeUrlHost("2001:db8::1"));
	EXPECT_EQ("[::1]", ComputeUrlHost("[::1]"));
	EXPECT_EQ("203.0.113.7", ComputeUrlHost("203.0.113.7"));
	EXPECT_EQ("registry.example.net", ComputeUrlHost("registry.example.net"));
	EXPECT_EQ("", ComputeUrlHost(""));
}

TEST(WebRtcPolicy, EndsAConnectionThatEnded)
{
	EXPECT_EQ(ConnectionEnd::Ended, ComputeConnectionEnd(true, true, 0, 0, 1, 0));
	EXPECT_EQ(ConnectionEnd::Ended, ComputeConnectionEnd(true, false, 0, 0, 0, 0));
}

TEST(WebRtcPolicy, GivesAnOfferItsTimeToOpen)
{
	EXPECT_EQ(ConnectionEnd::Keep, ComputeConnectionEnd(false, false, 1000, 0, 0, 1000 + kOpenTimeoutMs));
	EXPECT_EQ(ConnectionEnd::NeverOpened, ComputeConnectionEnd(false, false, 1000, 0, 0, 1001 + kOpenTimeoutMs));
	// [rc4l] Across the clock's wrap.
	EXPECT_EQ(ConnectionEnd::Keep, ComputeConnectionEnd(false, false, 0xFFFFFF00u, 0, 0, 0x100u));
	EXPECT_EQ(ConnectionEnd::NeverOpened, ComputeConnectionEnd(false, false, 0xFFFFFF00u, 0, 0, kOpenTimeoutMs + 0x100u));
}

TEST(WebRtcPolicy, EndsAnOpenConnectionOnlyWhenSilentWithNoDownload)
{
	EXPECT_EQ(ConnectionEnd::Keep, ComputeConnectionEnd(false, true, 0, 5000, 0, 5000 + kIdleTimeoutMs));
	EXPECT_EQ(ConnectionEnd::Idle, ComputeConnectionEnd(false, true, 0, 5000, 0, 5001 + kIdleTimeoutMs));
	EXPECT_EQ(ConnectionEnd::Keep, ComputeConnectionEnd(false, true, 0, 5000, 1, 5001 + kIdleTimeoutMs));
	EXPECT_EQ(ConnectionEnd::Keep, ComputeConnectionEnd(false, true, 0, 0xFFFFFF00u, 0, 0x100u));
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

TEST(WebRtcPolicy, KnowsALauncherReplyByItsFirstLong)
{
	EXPECT_TRUE(ComputeIsLauncherReply(kServerLauncherChallenge));
	EXPECT_TRUE(ComputeIsLauncherReply(kServerLauncherSegmented));
	EXPECT_TRUE(ComputeIsLauncherReply(kServerLauncherIgnoring));
	EXPECT_TRUE(ComputeIsLauncherReply(kServerLauncherBanned));
	EXPECT_FALSE(ComputeIsLauncherReply(kLauncherServerChallenge));
	EXPECT_FALSE(ComputeIsLauncherReply(-1));
}

TEST(WebRtcPolicy, ReadsTheFirstLongLeastSignificantByteFirst)
{
	const unsigned char challenge[] = { 0x77, 0x5D, 0x56, 0x00, 0xAA };
	EXPECT_EQ(kServerLauncherChallenge, ComputeFirstLong(challenge, sizeof challenge));
	const unsigned char high[] = { 0xFE, 0xFF, 0xFF, 0xFF };
	EXPECT_EQ(-2, ComputeFirstLong(high, sizeof high));
	EXPECT_EQ(-1, ComputeFirstLong(challenge, 3));
	EXPECT_EQ(-1, ComputeFirstLong(nullptr, 8));
}

TEST(WebRtcPolicy, KeysAnAddressByFamilyBytesAndPort)
{
	const unsigned char v4[4] = { 10, 0, 0, 1 };
	unsigned char v6[16] = {};
	v6[15] = 1;
	EXPECT_EQ(std::string("4\x0a\x00\x00\x01\x34\x12", 7), ComputePeerKey(false, v4, 0x1234));
	EXPECT_EQ(19u, ComputePeerKey(true, v6, 0x1234).size());
	EXPECT_NE(ComputePeerKey(false, v4, 0x1234), ComputePeerKey(false, v4, 0x1235));
	EXPECT_NE(ComputePeerKey(true, v6, 0x1234).substr(0, 1), ComputePeerKey(false, v4, 0x1234).substr(0, 1));
}

TEST(WebRtcPolicy, CountsAnIPv6AddressByItsBytesFoldedToFour)
{
	const unsigned char v4[4] = { 192, 168, 1, 81 };
	unsigned char out[4] = { 9, 9, 9, 9 };
	ComputeCountedAddress(false, v4, out);
	EXPECT_EQ(0, memcmp(v4, out, 4));

	unsigned char v6[16] = {};
	v6[0] = 0x20; v6[1] = 0x01; v6[4] = 0x0F; v6[15] = 0x01;
	ComputeCountedAddress(true, v6, out);
	const unsigned char folded[4] = { 0x20 ^ 0x0F, 0x01, 0x00, 0x01 };
	EXPECT_EQ(0, memcmp(folded, out, 4));
}

TEST(WebRtcPolicy, TakesTheHostFromARemoteAddress)
{
	EXPECT_EQ("203.0.113.7", ComputeRemoteHost("203.0.113.7:45678"));
	EXPECT_EQ("::ffff:172.18.0.3", ComputeRemoteHost("::ffff:172.18.0.3:45678"));
	EXPECT_EQ("fd00::1", ComputeRemoteHost("fd00::1:443"));
	EXPECT_EQ("noport", ComputeRemoteHost("noport"));
}

TEST(WebRtcPolicy, ReadsTheForwardedAddressFromThePath)
{
	EXPECT_EQ("203.0.113.7", ComputeForwardedFrom("/?from=203.0.113.7"));
	EXPECT_EQ("2001:db8::1", ComputeForwardedFrom("/?a=b&from=2001%3Adb8%3a%3A1&c=d"));
	EXPECT_EQ("", ComputeForwardedFrom("/"));
	EXPECT_EQ("", ComputeForwardedFrom("/?x=1&y=2"));
	EXPECT_EQ("", ComputeForwardedFrom("/?afrom=203.0.113.7"));
	EXPECT_EQ("", ComputeForwardedFrom("/?from="));
	EXPECT_EQ("%zz", ComputeForwardedFrom("/?from=%zz"));
	EXPECT_EQ("%3z", ComputeForwardedFrom("/?from=%3z"));
	EXPECT_EQ("1%3", ComputeForwardedFrom("/?from=1%3"));
	EXPECT_EQ("1%3", ComputeForwardedFrom("/?from=1%3&x=1"));
	EXPECT_EQ("", ComputeForwardedFrom("/?x=1&"));
}

TEST(WebRtcPolicy, BelievesOnlyALoopbackOrPrivateProxy)
{
	const unsigned char yes4[][4] = { { 10, 0, 0, 1 }, { 127, 0, 0, 1 }, { 172, 16, 0, 1 }, { 172, 31, 255, 255 }, { 192, 168, 1, 1 } };
	for (const auto &ip : yes4)
		EXPECT_TRUE(ComputeIsProxyAddress(false, ip));
	const unsigned char no4[][4] = { { 172, 32, 0, 1 }, { 172, 15, 0, 1 }, { 192, 169, 0, 1 }, { 192, 1, 0, 1 }, { 8, 8, 8, 8 }, { 11, 0, 0, 1 } };
	for (const auto &ip : no4)
		EXPECT_FALSE(ComputeIsProxyAddress(false, ip));

	unsigned char v6[16] = {};
	v6[15] = 1;
	EXPECT_TRUE(ComputeIsProxyAddress(true, v6));		// [rc4l] ::1
	memset(v6, 0, 16); v6[0] = 0xFD; v6[15] = 1;
	EXPECT_TRUE(ComputeIsProxyAddress(true, v6));		// [rc4l] fd00::1
	v6[0] = 0xFC;
	EXPECT_TRUE(ComputeIsProxyAddress(true, v6));		// [rc4l] fc00::1
	v6[0] = 0xFE; v6[1] = 0x80;
	EXPECT_TRUE(ComputeIsProxyAddress(true, v6));		// [rc4l] fe80::1
	v6[1] = 0xC0;
	EXPECT_FALSE(ComputeIsProxyAddress(true, v6));		// [rc4l] fec0::1
	v6[0] = 0x20; v6[1] = 0x01;
	EXPECT_FALSE(ComputeIsProxyAddress(true, v6));		// [rc4l] 2001::1
	memset(v6, 0, 16); v6[14] = 1;
	EXPECT_FALSE(ComputeIsProxyAddress(true, v6));		// [rc4l] ::100
	memset(v6, 0, 16); v6[10] = 0xFF; v6[11] = 0xFF; v6[12] = 172; v6[13] = 18; v6[15] = 3;
	EXPECT_TRUE(ComputeIsProxyAddress(true, v6));		// [rc4l] ::ffff:172.18.0.3
	v6[12] = 8; v6[13] = 8;
	EXPECT_FALSE(ComputeIsProxyAddress(true, v6));		// [rc4l] ::ffff:8.8.0.3
}

TEST(WebRtcPolicy, KeysASourceByItsIPv4AddressOrIPv6Slash64)
{
	const unsigned char v4[4] = { 203, 0, 113, 7 };
	EXPECT_EQ(std::string("4\xCB\x00\x71\x07", 5), ComputeSourceKey(false, v4));

	unsigned char mapped[16] = {};
	mapped[10] = 0xFF; mapped[11] = 0xFF;
	memcpy(mapped + 12, v4, 4);
	EXPECT_EQ(ComputeSourceKey(false, v4), ComputeSourceKey(true, mapped));

	unsigned char a[16] = { 0x20, 0x01, 0x0D, 0xB8, 0, 0, 0, 1 };
	unsigned char b[16] = { 0x20, 0x01, 0x0D, 0xB8, 0, 0, 0, 1 };
	a[15] = 1; b[15] = 2; b[9] = 7;
	EXPECT_EQ(ComputeSourceKey(true, a), ComputeSourceKey(true, b));
	EXPECT_EQ(std::string("6\x20\x01\x0D\xB8\x00\x00\x00\x01", 9), ComputeSourceKey(true, a));
	b[7] = 2;
	EXPECT_NE(ComputeSourceKey(true, a), ComputeSourceKey(true, b));
}

namespace {

void PutLong(unsigned char *at, uint32_t value)
{
	for (int i = 0; i < 4; ++i) at[i] = static_cast<unsigned char>(value >> (8 * i));
}

} // namespace

TEST(WebRtcPolicy, ReadsALauncherQuerysTime)
{
	unsigned char query[16] = {};
	PutLong(query, kLauncherServerChallenge);
	PutLong(query + 4, 0x1234);
	PutLong(query + 8, 0xA1B2C3D4u);
	uint32_t time = 0;
	EXPECT_TRUE(ComputeLauncherQueryTime(query, 12, time));
	EXPECT_EQ(0xA1B2C3D4u, time);
	EXPECT_FALSE(ComputeLauncherQueryTime(query, 11, time));
	EXPECT_FALSE(ComputeLauncherQueryTime(nullptr, 12, time));
}

TEST(WebRtcPolicy, TagsAWholeLauncherReplyByItsTime)
{
	unsigned char reply[8] = {};
	LauncherReplyTag tag;
	for (int32_t command : { kServerLauncherChallenge, kServerLauncherIgnoring, kServerLauncherBanned })
	{
		PutLong(reply, static_cast<uint32_t>(command));
		PutLong(reply + 4, 77);
		EXPECT_TRUE(ComputeLauncherReplyTag(reply, 8, tag));
		EXPECT_TRUE(tag.timed);
		EXPECT_EQ(77u, tag.time);
		EXPECT_FALSE(tag.more);
	}
	EXPECT_FALSE(ComputeLauncherReplyTag(reply, 7, tag));
	EXPECT_FALSE(ComputeLauncherReplyTag(reply, 3, tag));
}

TEST(WebRtcPolicy, TagsASegmentedLauncherReplysPieces)
{
	unsigned char piece[16] = {};
	PutLong(piece, static_cast<uint32_t>(kServerLauncherSegmented));
	PutLong(piece + 12, 99);
	LauncherReplyTag tag;

	piece[4] = 0; piece[5] = 1;
	EXPECT_TRUE(ComputeLauncherReplyTag(piece, 16, tag));
	EXPECT_TRUE(tag.timed);
	EXPECT_EQ(99u, tag.time);
	EXPECT_FALSE(tag.more);

	piece[5] = 3;
	EXPECT_TRUE(ComputeLauncherReplyTag(piece, 16, tag));
	EXPECT_TRUE(tag.timed);
	EXPECT_TRUE(tag.more);
	EXPECT_FALSE(ComputeLauncherReplyTag(piece, 15, tag));

	piece[4] = 1;
	EXPECT_TRUE(ComputeLauncherReplyTag(piece, 6, tag));
	EXPECT_FALSE(tag.timed);
	EXPECT_TRUE(tag.more);

	piece[4] = 2;
	EXPECT_TRUE(ComputeLauncherReplyTag(piece, 6, tag));
	EXPECT_FALSE(tag.timed);
	EXPECT_FALSE(tag.more);

	EXPECT_FALSE(ComputeLauncherReplyTag(piece, 5, tag));
}
