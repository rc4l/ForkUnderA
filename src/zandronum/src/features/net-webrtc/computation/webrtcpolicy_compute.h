// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The small rules browser play runs on: which port a server's WebRTC listener takes, how big a browser's packets are, where a browser reaches a registry, and what a registry passes on for it.

#ifndef ZX_WEBRTCPOLICY_COMPUTE_H
#define ZX_WEBRTCPOLICY_COMPUTE_H

#include <cstdint>
#include <string>

namespace zx { namespace webrtc {

// [rc4l] How far above its game port a server's WebRTC listener sits, clear of the run of game ports a host hands out.
const int kWebRtcPortOffset = 10000;

// [rc4l] A browser's packets fit one SCTP chunk at this size, so one lost datagram never takes a second packet with it.
const unsigned kBrowserPacketCap = 1200;

// [rc4l] The WebRTC listener's port for a server on gamePort, or 0 when that would pass the last port.
int ComputeWebRtcPort(int gamePort);

// [rc4l] The packet size a client is sent at: the server's own, capped at kBrowserPacketCap for a browser.
unsigned ComputeClientPacketSize(unsigned serverPacketSize, bool browser);

// [rc4l] The WebSocket a browser opens to the registry at host and port: wss through the registry's HTTPS proxy for a name, plain ws to the port itself for localhost or a literal address.
std::string ComputeRegistrySocketUrl(const std::string &host, int port);

// [rc4l] The launcher commands a browser may send, as networkshared.h numbers them, which the registry checks still match.
const int32_t kLauncherServerChallenge = 199;
const int32_t kLauncherRegistryChallenge = 5660028;

enum class BrowserRoute
{
	Refuse,
	Registry,	// [rc4l] a server-list query, for the registry itself
	Server,		// [rc4l] a launcher query, passed on to the server it names
};

// [rc4l] Where a registry takes a browser's datagram, by whether it names no address and the command it starts with: only list queries to itself and launcher queries to servers it lists.
BrowserRoute ComputeBrowserRoute(bool toRegistry, bool serverListed, int32_t firstLong);

// [rc4l] The stand-in v6 address a registry gives the browser on WebSocket connection, inside the discard-only prefix 100::/64 so no real sender has it.
void ComputeRelayAddress(uint32_t connection, unsigned char ip6[16]);

// [rc4l] The connection a stand-in address names, or false for any other address.
bool ComputeRelayConnection(const unsigned char ip6[16], uint32_t &connection);

// [rc4l] A count over a fixed window, which a registry keeps per browser and per server to bound what it relays.
struct RelayWindow
{
	long long startMs = 0;
	unsigned used = 0;
};

// [rc4l] Takes one from window at nowMs, a new window starting every windowMs; false once limit are used.
bool ComputeTakeRelayToken(RelayWindow &window, long long nowMs, unsigned limit, unsigned windowMs);

// [rc4l] Whether text is an address in digits, so a registry never looks up a name a browser sent it.
bool ComputeIsNumericAddress(const std::string &text);

// [rc4l] A browser's offer without its mDNS host candidates, which name a private address no server can resolve, so it fits the registry's packet.
std::string ComputeTrimOffer(const std::string &sdp);

}} // namespace zx::webrtc

#endif // ZX_WEBRTCPOLICY_COMPUTE_H
