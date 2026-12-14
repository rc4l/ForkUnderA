// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>

#include "features/net-webrtc/computation/signal_compute.h"

using namespace zx::webrtc;

namespace {

SignalMessage Make(SignalKind kind, const std::string &address, uint32_t requestId, const std::string &body)
{
	SignalMessage m;
	m.kind = kind;
	m.address = address;
	m.requestId = requestId;
	m.body = body;
	return m;
}

} // namespace

TEST(Signal, RoundTripsEveryKind)
{
	for (SignalKind kind : { SignalKind::Datagram, SignalKind::Offer, SignalKind::Answer })
	{
		const SignalMessage in = Make(kind, "203.0.113.7:10666", 0xA1B2C3D4u, std::string("v=0\r\n\0x", 8));
		SignalMessage out;
		ASSERT_TRUE(ComputeDecodeSignal(ComputeEncodeSignal(in), out));
		EXPECT_EQ(in.kind, out.kind);
		EXPECT_EQ(in.address, out.address);
		EXPECT_EQ(in.requestId, out.requestId);
		EXPECT_EQ(in.body, out.body);
	}
}

TEST(Signal, AnEmptyAddressMeansTheRegistry)
{
	SignalMessage out;
	ASSERT_TRUE(ComputeDecodeSignal(ComputeEncodeSignal(Make(SignalKind::Datagram, "", 0, "x")), out));
	EXPECT_TRUE(out.address.empty());
	EXPECT_EQ("x", out.body);
}

TEST(Signal, WritesTheRequestIdBigEndian)
{
	const std::string bytes = ComputeEncodeSignal(Make(SignalKind::Offer, "a", 0x01020304u, ""));
	ASSERT_EQ(7u, bytes.size());
	EXPECT_EQ(std::string("\x02\x01" "a" "\x01\x02\x03\x04", 7), bytes);
}

TEST(Signal, RefusesTooShort)
{
	SignalMessage out;
	EXPECT_FALSE(ComputeDecodeSignal(std::string("\x01\x00\x00\x00\x00", 5), out));
}

TEST(Signal, RefusesAnUnknownKind)
{
	SignalMessage out;
	EXPECT_FALSE(ComputeDecodeSignal(std::string("\x00\x00\x00\x00\x00\x00", 6), out));
	EXPECT_FALSE(ComputeDecodeSignal(std::string("\x04\x00\x00\x00\x00\x00", 6), out));
}

TEST(Signal, RefusesAnAddressPastTheMessage)
{
	SignalMessage out;
	EXPECT_FALSE(ComputeDecodeSignal(std::string("\x01\x05" "ab" "\x00\x00\x00\x00", 8), out));
}

TEST(Signal, RefusesAnAddressOverTheLimit)
{
	SignalMessage out;
	const std::string address(kSignalMaxAddress + 1, 'a');
	EXPECT_FALSE(ComputeDecodeSignal(ComputeEncodeSignal(Make(SignalKind::Datagram, address, 0, "")), out));
	EXPECT_TRUE(ComputeDecodeSignal(ComputeEncodeSignal(Make(SignalKind::Datagram, std::string(kSignalMaxAddress, 'a'), 0, "")), out));
}

TEST(Signal, RefusesABodyOverTheLimit)
{
	SignalMessage out;
	EXPECT_FALSE(ComputeDecodeSignal(ComputeEncodeSignal(Make(SignalKind::Datagram, "a", 0, std::string(kSignalMaxBody + 1, 'b'))), out));
	EXPECT_TRUE(ComputeDecodeSignal(ComputeEncodeSignal(Make(SignalKind::Datagram, "a", 0, std::string(kSignalMaxBody, 'b'))), out));
}
