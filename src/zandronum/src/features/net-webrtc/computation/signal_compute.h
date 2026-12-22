// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The messages a browser and its registry trade over the registry's WebSocket: a datagram to or from an address, and a join's offer and answer.

#ifndef ZX_SIGNAL_COMPUTE_H
#define ZX_SIGNAL_COMPUTE_H

#include <cstddef>
#include <cstdint>
#include <string>

namespace zx { namespace webrtc {

enum class SignalKind : uint8_t
{
	Datagram = 1,	// [rc4l] an engine datagram to or from address, where an empty address is the registry itself
	Offer = 2,		// [rc4l] a browser's WebRTC offer for the server at address
	Answer = 3,		// [rc4l] that server's answer, under the offer's request id
	Refused = 4,	// [rc4l] the registry's word that it did not pass an offer on, with why in body
};

struct SignalMessage
{
	SignalKind kind = SignalKind::Datagram;
	std::string address;	// [rc4l] "ip:port" as NETADDRESS_s::ToString writes it
	uint32_t requestId = 0;
	std::string body;
};

// [rc4l] The longest address and body a message may carry, so neither side buffers more on a stranger's say-so.
const size_t kSignalMaxAddress = 64;
const size_t kSignalMaxBody = 16384;

// [rc4l] The message as bytes: kind, address length, address, request id (big-endian), body.
std::string ComputeEncodeSignal(const SignalMessage &message);

// [rc4l] The message in bytes, or false for anything malformed or over the limits.
bool ComputeDecodeSignal(const std::string &bytes, SignalMessage &out);

// [rc4l] The longest refusal reason a browser shows.
const size_t kShownReason = 80;

// [rc4l] A refusal's reason as the console may show it: its first kShownReason characters, with any that are not printable ASCII as '?'.
std::string ComputeShownReason(const std::string &body);

}} // namespace zx::webrtc

#endif // ZX_SIGNAL_COMPUTE_H
