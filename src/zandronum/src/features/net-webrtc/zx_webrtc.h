// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Browser players over WebRTC: a server's listener for the offers its registry relays, and a browser build's whole transport.

#ifndef ZX_WEBRTC_H
#define ZX_WEBRTC_H

#include <cstdint>

struct NETADDRESS_s;

namespace zx { namespace webrtc {

// [rc4l] Whether every datagram goes through here, which a browser build's do since it has no socket.
bool CarriesEverything();

// [rc4l] Whether address is a browser reached over a data channel rather than plain UDP.
bool IsPeer(const NETADDRESS_s &address);

// [rc4l] Sends a datagram's encoded bytes to address over WebRTC; false when that is not this transport's to send, leaving it to the socket.
bool Send(const NETADDRESS_s &address, const unsigned char *bytes, int length);

// [rc4l] A server answering the browser offer its registry relayed under requestId; the answer goes back to registry from Tick.
void HandleOffer(uint32_t requestId, const char *sdp, const NETADDRESS_s &registry);

// [rc4l] Main thread, once a tic: sends what the WebRTC threads finished, closes what ended and prints what they logged.
void Tick();

// [rc4l] The client left the server at address, so a browser closes its connection there once nothing else uses it.
void Leave(const NETADDRESS_s &address);

// [rc4l] Whether a server can take browser players now, which it tells its registry so offers go only to servers that can answer them.
bool AcceptsBrowsers();

// [rc4l] Closes every connection, at shutdown.
void Shutdown();

}} // namespace zx::webrtc

#endif // ZX_WEBRTC_H
