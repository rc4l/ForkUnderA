// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/net-webrtc/computation/webrtcpolicy_compute.h"

#include <cstring>

namespace zx { namespace webrtc {

namespace {

// [rc4l] 100::/64 then two zero bytes, ahead of the connection id.
const unsigned char kRelayPrefix[12] = { 0x01, 0x00, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };

bool IsLiteralOrLocal(const std::string &host)
{
	if (host == "localhost" || host.find(':') != std::string::npos) return true;
	for (char c : host)
		if (c != '.' && (c < '0' || c > '9')) return false;
	return !host.empty();
}

} // namespace

int ComputeWebRtcPort(int gamePort)
{
	const int port = gamePort + kWebRtcPortOffset;
	return (gamePort > 0 && port <= 65535) ? port : 0;
}

unsigned ComputeClientPacketSize(unsigned serverPacketSize, bool browser)
{
	return (browser && serverPacketSize > kBrowserPacketCap) ? kBrowserPacketCap : serverPacketSize;
}

std::string ComputeRegistrySocketUrl(const std::string &host, int port)
{
	if (!IsLiteralOrLocal(host)) return "wss://" + host + "/";
	const std::string bracketed = (host.find(':') != std::string::npos) ? "[" + host + "]" : host;
	return "ws://" + bracketed + ":" + std::to_string(port) + "/";
}

BrowserRoute ComputeBrowserRoute(bool toRegistry, bool serverListed, int32_t firstLong)
{
	if (toRegistry)
		return (firstLong == kLauncherRegistryChallenge || firstLong == kLauncherServerChallenge) ? BrowserRoute::Registry : BrowserRoute::Refuse;
	return (serverListed && firstLong == kLauncherServerChallenge) ? BrowserRoute::Server : BrowserRoute::Refuse;
}

void ComputeRelayAddress(uint32_t connection, unsigned char ip6[16])
{
	memcpy(ip6, kRelayPrefix, sizeof kRelayPrefix);
	for (int i = 0; i < 4; ++i)
		ip6[12 + i] = static_cast<unsigned char>((connection >> (24 - 8 * i)) & 0xFF);
}

bool ComputeRelayConnection(const unsigned char ip6[16], uint32_t &connection)
{
	if (memcmp(ip6, kRelayPrefix, sizeof kRelayPrefix) != 0) return false;
	connection = 0;
	for (int i = 12; i < 16; ++i)
		connection = (connection << 8) | ip6[i];
	return true;
}

bool ComputeTakeRelayToken(RelayWindow &window, long long nowMs, unsigned limit, unsigned windowMs)
{
	if (nowMs - window.startMs >= static_cast<long long>(windowMs) || nowMs < window.startMs)
	{
		window.startMs = nowMs;
		window.used = 0;
	}
	if (window.used >= limit) return false;
	++window.used;
	return true;
}

bool ComputeIsLauncherReply(int32_t firstLong)
{
	return firstLong == kServerLauncherChallenge || firstLong == kServerLauncherSegmented
		|| firstLong == kServerLauncherIgnoring || firstLong == kServerLauncherBanned;
}

int32_t ComputeFirstLong(const unsigned char *bytes, size_t length)
{
	if (bytes == nullptr || length < 4) return -1;
	return static_cast<int32_t>(bytes[0] | (bytes[1] << 8) | (bytes[2] << 16) | (static_cast<uint32_t>(bytes[3]) << 24));
}

std::string ComputePeerKey(bool isIPv6, const unsigned char *ip, uint16_t port)
{
	std::string key(1, isIPv6 ? '6' : '4');
	key.append(reinterpret_cast<const char *>(ip), isIPv6 ? 16 : 4);
	key.push_back(static_cast<char>(port & 0xFF));
	key.push_back(static_cast<char>(port >> 8));
	return key;
}

void ComputeCountedAddress(bool isIPv6, const unsigned char *ip, unsigned char out[4])
{
	if (!isIPv6)
	{
		memcpy(out, ip, 4);
		return;
	}
	memset(out, 0, 4);
	for (int i = 0; i < 16; ++i) out[i % 4] ^= ip[i];
}

bool ComputeIsNumericAddress(const std::string &text)
{
	if (text.empty()) return false;
	for (char c : text)
	{
		const bool hex = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
		if (!hex && c != '.' && c != ':' && c != '[' && c != ']') return false;
	}
	return true;
}

std::string ComputeTrimOffer(const std::string &sdp)
{
	std::string out;
	out.reserve(sdp.size());
	size_t start = 0;
	while (start < sdp.size())
	{
		size_t end = sdp.find('\n', start);
		end = (end == std::string::npos) ? sdp.size() : end + 1;
		const std::string line = sdp.substr(start, end - start);
		if (!(line.compare(0, 12, "a=candidate:") == 0 && line.find(".local ") != std::string::npos))
			out += line;
		start = end;
	}
	return out;
}

}} // namespace zx::webrtc
