// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/net-webrtc/computation/stun_compute.h"

#include <cstring>

namespace zx { namespace webrtc {

namespace {

const unsigned char kCookie[4] = { 0x21, 0x12, 0xA4, 0x42 };

} // namespace

bool ComputeIsStunBindingRequest(const unsigned char *data, size_t length)
{
	if (data == nullptr || length < kStunHeaderSize) return false;
	if (data[0] != 0x00 || data[1] != 0x01) return false;
	if (memcmp(data + 4, kCookie, 4) != 0) return false;
	const size_t bodyLength = (static_cast<size_t>(data[2]) << 8) | data[3];
	return (bodyLength % 4) == 0 && bodyLength == length - kStunHeaderSize;
}

size_t ComputeStunBindingResponse(const unsigned char *request, size_t length, const unsigned char *ip, size_t ipLength,
	uint16_t port, unsigned char *out, size_t capacity)
{
	if (!ComputeIsStunBindingRequest(request, length) || ip == nullptr || (ipLength != 4 && ipLength != 16)) return 0;
	const size_t attributeLength = 4 + ipLength;
	const size_t total = kStunHeaderSize + 4 + attributeLength;
	if (out == nullptr || capacity < total) return 0;

	out[0] = 0x01;
	out[1] = 0x01;
	out[2] = 0x00;
	out[3] = static_cast<unsigned char>(4 + attributeLength);
	memcpy(out + 4, request + 4, 16);

	unsigned char *attribute = out + kStunHeaderSize;
	attribute[0] = 0x00;
	attribute[1] = 0x20;
	attribute[2] = 0x00;
	attribute[3] = static_cast<unsigned char>(attributeLength);
	attribute[4] = 0x00;
	attribute[5] = (ipLength == 4) ? 0x01 : 0x02;
	attribute[6] = static_cast<unsigned char>((port >> 8) ^ kCookie[0]);
	attribute[7] = static_cast<unsigned char>((port & 0xFF) ^ kCookie[1]);
	// [rc4l] The address is XORed with the cookie followed by the transaction id, which is the header's bytes 4 to 19.
	for (size_t i = 0; i < ipLength; ++i)
		attribute[8 + i] = static_cast<unsigned char>(ip[i] ^ request[4 + i]);
	return total;
}

}} // namespace zx::webrtc
