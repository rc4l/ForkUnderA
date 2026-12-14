// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>

#include "features/net-webrtc/computation/stun_compute.h"

#include <cstring>
#include <vector>

using namespace zx::webrtc;

namespace {

// [rc4l] A Binding request with transaction id 1..12 and body bodyLength bytes long.
std::vector<unsigned char> Request(size_t bodyLength = 0)
{
	std::vector<unsigned char> r = { 0x00, 0x01, static_cast<unsigned char>(bodyLength >> 8), static_cast<unsigned char>(bodyLength & 0xFF),
		0x21, 0x12, 0xA4, 0x42, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12 };
	r.resize(r.size() + bodyLength, 0);
	return r;
}

} // namespace

TEST(Stun, KnowsABindingRequest)
{
	const std::vector<unsigned char> r = Request();
	EXPECT_TRUE(ComputeIsStunBindingRequest(r.data(), r.size()));
	const std::vector<unsigned char> withAttributes = Request(8);
	EXPECT_TRUE(ComputeIsStunBindingRequest(withAttributes.data(), withAttributes.size()));
}

TEST(Stun, RefusesWhatIsNotOne)
{
	std::vector<unsigned char> r = Request();
	EXPECT_FALSE(ComputeIsStunBindingRequest(nullptr, 20));
	EXPECT_FALSE(ComputeIsStunBindingRequest(r.data(), 19));
	r[0] = 0x01;
	EXPECT_FALSE(ComputeIsStunBindingRequest(r.data(), r.size()));
	r = Request();
	r[1] = 0x11;
	EXPECT_FALSE(ComputeIsStunBindingRequest(r.data(), r.size()));
	r = Request();
	r[5] = 0x13;
	EXPECT_FALSE(ComputeIsStunBindingRequest(r.data(), r.size()));
	// [rc4l] A body that is not whole words, or a length that disagrees with the datagram.
	r = Request(6);
	EXPECT_FALSE(ComputeIsStunBindingRequest(r.data(), r.size()));
	r = Request(8);
	EXPECT_FALSE(ComputeIsStunBindingRequest(r.data(), r.size() - 4));
}

TEST(Stun, AnswersAV4Sender)
{
	const std::vector<unsigned char> r = Request();
	const unsigned char ip[4] = { 203, 0, 113, 7 };
	unsigned char out[kStunMaxResponse];
	ASSERT_EQ(32u, ComputeStunBindingResponse(r.data(), r.size(), ip, 4, 54321, out, sizeof out));
	const unsigned char expected[32] = { 0x01, 0x01, 0x00, 0x0C, 0x21, 0x12, 0xA4, 0x42, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12,
		0x00, 0x20, 0x00, 0x08, 0x00, 0x01,
		static_cast<unsigned char>((54321 >> 8) ^ 0x21), static_cast<unsigned char>((54321 & 0xFF) ^ 0x12),
		203 ^ 0x21, 0 ^ 0x12, 113 ^ 0xA4, 7 ^ 0x42 };
	EXPECT_EQ(0, memcmp(expected, out, 32));
}

TEST(Stun, AnswersAV6SenderWithTheTransactionIdInTheMask)
{
	const std::vector<unsigned char> r = Request();
	unsigned char ip[16];
	for (int i = 0; i < 16; ++i) ip[i] = static_cast<unsigned char>(0xF0 + i);
	unsigned char out[kStunMaxResponse];
	ASSERT_EQ(kStunMaxResponse, ComputeStunBindingResponse(r.data(), r.size(), ip, 16, 10666, out, sizeof out));
	EXPECT_EQ(0x18, out[3]);
	EXPECT_EQ(0x14, out[23]);
	EXPECT_EQ(0x02, out[25]);
	for (int i = 0; i < 16; ++i) EXPECT_EQ(ip[i], out[28 + i] ^ r[4 + i]);
}

TEST(Stun, AnswersNothingItCannot)
{
	const std::vector<unsigned char> r = Request();
	const unsigned char ip[4] = { 1, 2, 3, 4 };
	unsigned char out[kStunMaxResponse];
	EXPECT_EQ(0u, ComputeStunBindingResponse(r.data(), 19, ip, 4, 1, out, sizeof out));
	EXPECT_EQ(0u, ComputeStunBindingResponse(r.data(), r.size(), nullptr, 4, 1, out, sizeof out));
	EXPECT_EQ(0u, ComputeStunBindingResponse(r.data(), r.size(), ip, 5, 1, out, sizeof out));
	EXPECT_EQ(0u, ComputeStunBindingResponse(r.data(), r.size(), ip, 4, 1, nullptr, sizeof out));
	EXPECT_EQ(0u, ComputeStunBindingResponse(r.data(), r.size(), ip, 4, 1, out, 31));
}
