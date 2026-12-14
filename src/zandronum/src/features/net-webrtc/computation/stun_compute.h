// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The registry's STUN answer (RFC 8489 Binding): a request on its UDP port gets back the address it came from, which is how a browser or a server learns its public address.

#ifndef ZX_STUN_COMPUTE_H
#define ZX_STUN_COMPUTE_H

#include <cstddef>
#include <cstdint>

namespace zx { namespace webrtc {

const size_t kStunHeaderSize = 20;
// [rc4l] A Binding success response with one XOR-MAPPED-ADDRESS for a v6 address, the longest this writes.
const size_t kStunMaxResponse = kStunHeaderSize + 4 + 20;

// [rc4l] Whether a datagram is a STUN Binding request, told apart from the registry's own traffic by the magic cookie and a length that matches.
bool ComputeIsStunBindingRequest(const unsigned char *data, size_t length);

// [rc4l] The Binding success response to request telling the sender it came from ip (4 or 16 bytes, network order) and port; its length, or 0 when request is not a Binding request, ip is neither length or out is too small.
size_t ComputeStunBindingResponse(const unsigned char *request, size_t length, const unsigned char *ip, size_t ipLength,
	uint16_t port, unsigned char *out, size_t capacity);

}} // namespace zx::webrtc

#endif // ZX_STUN_COMPUTE_H
