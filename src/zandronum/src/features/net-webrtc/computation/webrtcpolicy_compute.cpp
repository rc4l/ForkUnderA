// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/net-webrtc/computation/webrtcpolicy_compute.h"

#include <cctype>
#include <cstring>

namespace zx { namespace webrtc {

namespace {

// [rc4l] 100::/64 then two zero bytes, ahead of the connection id.
const unsigned char kRelayPrefix[12] = { 0x01, 0x00, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };

int HexValue(char c)
{
	return (c <= '9') ? c - '0' : (tolower(static_cast<unsigned char>(c)) - 'a' + 10);
}

// [rc4l] Whether an IPv6 address is an IPv4 one mapped into ::ffff:0:0/96.
bool IsMappedV4(const unsigned char *ip)
{
	static const unsigned char prefix[12] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xFF };
	return memcmp(ip, prefix, sizeof prefix) == 0;
}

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

std::string ComputeUrlHost(const std::string &host)
{
	return (host.find(':') != std::string::npos && host[0] != '[') ? "[" + host + "]" : host;
}

std::string ComputeRegistrySocketUrl(const std::string &host, int port, bool pageSecure)
{
	if (!IsLiteralOrLocal(host)) return "wss://" + host + "/";
	// [rc4l] A browser lets an https page open plain ws to this machine alone, and throws for any other.
	if (pageSecure && host != "localhost" && host != "::1" && host.compare(0, 4, "127.") != 0) return "";
	return "ws://" + ComputeUrlHost(host) + ":" + std::to_string(port) + "/";
}

ConnectionEnd ComputeConnectionEnd(bool ended, bool open, unsigned startedMs, unsigned lastHeardMs, unsigned wadChannels, unsigned nowMs)
{
	if (ended) return ConnectionEnd::Ended;
	if (!open) return (nowMs - startedMs > kOpenTimeoutMs) ? ConnectionEnd::NeverOpened : ConnectionEnd::Keep;
	return (wadChannels == 0 && nowMs - lastHeardMs > kIdleTimeoutMs) ? ConnectionEnd::Idle : ConnectionEnd::Keep;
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

std::string ComputeRemoteHost(const std::string &remoteAddress)
{
	const size_t colon = remoteAddress.rfind(':');
	return (colon == std::string::npos) ? remoteAddress : remoteAddress.substr(0, colon);
}

std::string ComputeForwardedFrom(const std::string &path)
{
	const size_t query = path.find('?');
	if (query == std::string::npos) return "";
	size_t at = query + 1;
	while (at < path.size())
	{
		size_t end = path.find('&', at);
		if (end == std::string::npos) end = path.size();
		if (path.compare(at, 5, "from=") == 0)
		{
			std::string out;
			for (size_t i = at + 5; i < end; ++i)
			{
				// [rc4l] A proxy may escape an IPv6 address's colons.
				if (path[i] == '%' && i + 2 < end && isxdigit(static_cast<unsigned char>(path[i + 1])) && isxdigit(static_cast<unsigned char>(path[i + 2])))
				{
					out.push_back(static_cast<char>(HexValue(path[i + 1]) * 16 + HexValue(path[i + 2])));
					i += 2;
				}
				else out.push_back(path[i]);
			}
			return out;
		}
		at = end + 1;
	}
	return "";
}

bool ComputeIsProxyAddress(bool isIPv6, const unsigned char *ip)
{
	if (isIPv6)
	{
		if (IsMappedV4(ip)) return ComputeIsProxyAddress(false, ip + 12);
		static const unsigned char loopback[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1 };
		return memcmp(ip, loopback, 16) == 0 || (ip[0] & 0xFE) == 0xFC || (ip[0] == 0xFE && (ip[1] & 0xC0) == 0x80);
	}
	return ip[0] == 10 || ip[0] == 127 || (ip[0] == 172 && (ip[1] & 0xF0) == 16) || (ip[0] == 192 && ip[1] == 168);
}

std::string ComputeSourceKey(bool isIPv6, const unsigned char *ip)
{
	if (isIPv6 && IsMappedV4(ip)) return ComputeSourceKey(false, ip + 12);
	std::string key(1, isIPv6 ? '6' : '4');
	key.append(reinterpret_cast<const char *>(ip), isIPv6 ? 8 : 4);
	return key;
}

bool ComputeLauncherQueryTime(const unsigned char *decoded, size_t length, uint32_t &time)
{
	if (decoded == nullptr || length < 12) return false;
	time = static_cast<uint32_t>(ComputeFirstLong(decoded + 8, 4));
	return true;
}

bool ComputeLauncherReplyTag(const unsigned char *decoded, size_t length, LauncherReplyTag &tag)
{
	tag = LauncherReplyTag();
	if (ComputeFirstLong(decoded, length) != kServerLauncherSegmented)
	{
		if (length < 8) return false;
		tag.timed = true;
		tag.time = static_cast<uint32_t>(ComputeFirstLong(decoded + 4, 4));
		return true;
	}
	// [rc4l] A piece's number and count follow the command, then its offset, size and the whole size, then the reply, whose first long is the time.
	if (length < 6) return false;
	tag.more = decoded[4] + 1 < decoded[5];
	if (decoded[4] != 0) return true;
	if (length < 16) return false;
	tag.timed = true;
	tag.time = static_cast<uint32_t>(ComputeFirstLong(decoded + 12, 4));
	return true;
}

}} // namespace zx::webrtc
