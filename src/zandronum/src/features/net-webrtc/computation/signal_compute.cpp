// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/net-webrtc/computation/signal_compute.h"

namespace zx { namespace webrtc {

std::string ComputeEncodeSignal(const SignalMessage &message)
{
	std::string out;
	out.reserve(6 + message.address.size() + message.body.size());
	out.push_back(static_cast<char>(message.kind));
	out.push_back(static_cast<char>(message.address.size()));
	out += message.address;
	for (int shift = 24; shift >= 0; shift -= 8)
		out.push_back(static_cast<char>((message.requestId >> shift) & 0xFF));
	out += message.body;
	return out;
}

bool ComputeDecodeSignal(const std::string &bytes, SignalMessage &out)
{
	if (bytes.size() < 6) return false;
	const uint8_t kind = static_cast<uint8_t>(bytes[0]);
	if (kind < static_cast<uint8_t>(SignalKind::Datagram) || kind > static_cast<uint8_t>(SignalKind::Refused)) return false;
	const size_t addressLength = static_cast<uint8_t>(bytes[1]);
	if (addressLength > kSignalMaxAddress || bytes.size() < 6 + addressLength) return false;
	const size_t bodyStart = 6 + addressLength;
	if (bytes.size() - bodyStart > kSignalMaxBody) return false;
	out.kind = static_cast<SignalKind>(kind);
	out.address = bytes.substr(2, addressLength);
	out.requestId = 0;
	for (size_t i = 2 + addressLength; i < bodyStart; ++i)
		out.requestId = (out.requestId << 8) | static_cast<uint8_t>(bytes[i]);
	out.body = bytes.substr(bodyStart);
	return true;
}

std::string ComputeShownReason(const std::string &body)
{
	std::string out = body.substr(0, kShownReason);
	for (char &c : out)
		if (c < 0x20 || c > 0x7E) c = '?';
	return out;
}

}} // namespace zx::webrtc
