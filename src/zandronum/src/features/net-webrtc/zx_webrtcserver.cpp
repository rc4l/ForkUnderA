// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "networkheaders.h"

#include "features/net-webrtc/zx_webrtc.h"
#include "features/net-webrtc/computation/webrtcpolicy_compute.h"
#include "features/net-transport/recvthread.h"
#include "features/wad-serve/zx_wadserve.h"

#include "c_console.h"
#include "i_system.h"
#include "network.h"
#include "networkshared.h"

#include <rtc/rtc.hpp>

#include <chrono>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace zx { namespace webrtc {

namespace {

// [rc4l] Browsers being answered or playing at once, past which an offer is refused so the registry cannot be used to make a server hold connections.
const size_t kMaxConnections = 64;
// [rc4l] How long an answered offer may take to open its game channel before it is closed.
const unsigned kOpenTimeoutMs = 20000;
// [rc4l] Lines held for the console between ticks, past which more are dropped so browsers cannot grow them without end.
const size_t kMaxLogLines = 64;

struct Connection
{
	std::shared_ptr<rtc::PeerConnection> pc;
	std::shared_ptr<rtc::DataChannel> game;
	unsigned startedMs = 0;
	bool open = false;
	bool ended = false;
	std::string key;			// [rc4l] PeerKey of the browser's address once its game channel opened
	sockaddr_storage from;		// [rc4l] that address as the receive queue hands it to the engine
	int fromLength = 0;
};

struct Answer
{
	uint32_t requestId;
	std::string sdp;
	NETADDRESS_s registry;
};

std::mutex g_mutex;
std::vector<std::shared_ptr<Connection>> g_connections;
std::map<std::string, std::shared_ptr<Connection>> g_peers;
std::vector<Answer> g_answers;
std::vector<std::string> g_log;
bool g_loggerReady = false;
// [rc4l] libdatachannel's warnings, under a lock of their own since it logs from inside calls made with g_mutex held.
std::mutex g_libLogMutex;
std::vector<std::string> g_libLog;

std::string PeerKey(const NETADDRESS_s &address)
{
	return ComputePeerKey(address.bIsIPv6, address.bIsIPv6 ? address.abIP6 : address.abIP, address.usPort);
}

// [rc4l] Holds a line for the console, with g_mutex held.
void LogLocked(const std::string &line)
{
	if (g_log.size() < kMaxLogLines) g_log.push_back(line);
}

// [rc4l] The browser's address on the pair ICE chose, as a socket address and as the engine's.
bool RemoteAddress(rtc::PeerConnection &pc, sockaddr_storage &out, int &outLength, NETADDRESS_s &address)
{
	rtc::Candidate remote;
	if (!pc.getSelectedCandidatePair(nullptr, &remote) || !remote.address() || !remote.port()) return false;
	addrinfo hints = {};
	hints.ai_flags = AI_NUMERICHOST;
	hints.ai_socktype = SOCK_DGRAM;
	addrinfo *found = nullptr;
	if (getaddrinfo(remote.address()->c_str(), std::to_string(*remote.port()).c_str(), &hints, &found) != 0 || found == nullptr) return false;
	memset(&out, 0, sizeof out);
	memcpy(&out, found->ai_addr, found->ai_addrlen);
	outLength = static_cast<int>(found->ai_addrlen);
	freeaddrinfo(found);
	address.LoadFromSocketAddress(reinterpret_cast<const sockaddr &>(out));
	return true;
}

// [rc4l] An address as text from a buffer of its own, since ToString's is shared with the main thread.
std::string Describe(const NETADDRESS_s &address)
{
	char text[64];
	if (!address.bIsIPv6)
	{
		snprintf(text, sizeof text, "%u.%u.%u.%u:%u", address.abIP[0], address.abIP[1], address.abIP[2], address.abIP[3], ntohs(address.usPort));
		return text;
	}
	// [rc4l] AddressToStringNoPort formats the IPv6 bytes only, so it serves the IPv6 case alone.
	const std::string host = address.AddressToStringNoPort(text, sizeof text);
	return "[" + host + "]:" + std::to_string(ntohs(address.usPort));
}

// [rc4l] A game channel that opened: the browser is known by its real address from here on, and its datagrams join the socket's.
void GameChannelOpened(const std::shared_ptr<Connection> &connection)
{
	NETADDRESS_s address;
	sockaddr_storage from;
	int fromLength = 0;
	if (!RemoteAddress(*connection->pc, from, fromLength, address))
	{
		std::lock_guard<std::mutex> lock(g_mutex);
		LogLocked("WebRTC: a browser's game channel opened with no address to know it by, so it is closed.\n");
		connection->ended = true;
		return;
	}
	{
		std::lock_guard<std::mutex> lock(g_mutex);
		connection->from = from;
		connection->fromLength = fromLength;
		connection->key = PeerKey(address);
		connection->open = true;
		g_peers[connection->key] = connection;
		LogLocked("WebRTC: a browser joined from " + Describe(address) + ".\n");
	}
	std::weak_ptr<Connection> weak = connection;
	connection->game->onMessage([weak](rtc::binary data) {
		std::shared_ptr<Connection> c = weak.lock();
		if (c) zx::nettransport::QueueDatagram(reinterpret_cast<const unsigned char *>(data.data()), static_cast<int>(data.size()), &c->from, c->fromLength);
	}, [](rtc::string) {});
}

// [rc4l] Bytes a wad channel may have queued before its pump waits, so a file is read no faster than the browser takes it.
const size_t kWadBuffered = 1 << 20;
// [rc4l] The bytes a wad channel's pump sends at once, which is also the largest message a browser may send us, since libdatachannel holds both directions to one limit.
const size_t kWadChunk = 16384;

// [rc4l] Two connected loopback TCP sockets, so wad-serve serves one end as it would any download while the other is pumped to the browser.
bool LoopbackPair(SOCKET &ours, SOCKET &theirs)
{
	const SOCKET listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
	if (listener == INVALID_SOCKET) return false;
	sockaddr_in address;
	memset(&address, 0, sizeof address);
	address.sin_family = AF_INET;
	address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	socklen_t length = sizeof address;
	ours = theirs = INVALID_SOCKET;
	if (bind(listener, reinterpret_cast<sockaddr *>(&address), sizeof address) == 0 && listen(listener, 1) == 0
		&& getsockname(listener, reinterpret_cast<sockaddr *>(&address), &length) == 0)
	{
		ours = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
		if (ours != INVALID_SOCKET && connect(ours, reinterpret_cast<sockaddr *>(&address), sizeof address) == 0)
			theirs = accept(listener, nullptr, nullptr);
	}
	closesocket(listener);
	if (theirs != INVALID_SOCKET) return true;
	if (ours != INVALID_SOCKET) closesocket(ours);
	return false;
}

// [rc4l] A browser's wad channel, carrying the HTTP wad-serve speaks: its bytes go to wad-serve and wad-serve's come back, as from the browser's own address.
void WadChannelOpened(const std::shared_ptr<rtc::PeerConnection> &pc, const std::shared_ptr<rtc::DataChannel> &channel)
{
	sockaddr_storage from;
	int fromLength = 0;
	NETADDRESS_s address;
	SOCKET ours, theirs;
	if (!RemoteAddress(*pc, from, fromLength, address) || !LoopbackPair(ours, theirs))
	{
		channel->close();
		return;
	}
	unsigned char four[4];
	ComputeCountedAddress(address.bIsIPv6, address.bIsIPv6 ? address.abIP6 : address.abIP, four);
	unsigned long counted = 0;
	memcpy(&counted, four, 4);
	if (!zx::wadserve::ServeAdopted(static_cast<uintptr_t>(theirs), counted))
	{
		closesocket(ours);
		channel->close();
		return;
	}
	// [rc4l] The socket is closed once, by the pump, so a callback after that cannot reach a handle the system has since given to something else.
	struct Pipe { std::mutex mutex; SOCKET sock; };
	const std::shared_ptr<Pipe> pipe = std::make_shared<Pipe>();
	pipe->sock = ours;
	channel->onMessage([pipe](rtc::binary data) {
		std::lock_guard<std::mutex> lock(pipe->mutex);
		if (pipe->sock != INVALID_SOCKET) send(pipe->sock, reinterpret_cast<const char *>(data.data()), static_cast<int>(data.size()), 0);
	}, [](rtc::string) {});
	channel->onClosed([pipe]() {
		std::lock_guard<std::mutex> lock(pipe->mutex);
		if (pipe->sock != INVALID_SOCKET) shutdown(pipe->sock, 2);
	});
	std::thread([pipe, ours, channel]() {
		char chunk[kWadChunk];
		for (;;)
		{
			const int n = static_cast<int>(recv(ours, chunk, sizeof chunk, 0));
			if (n <= 0 || channel->isClosed()) break;
			while (channel->isOpen() && channel->bufferedAmount() > kWadBuffered)
				std::this_thread::sleep_for(std::chrono::milliseconds(10));
			if (!channel->isOpen()) break;
			try { channel->send(reinterpret_cast<const std::byte *>(chunk), static_cast<size_t>(n)); }
			catch (const std::exception &) { break; }
		}
		{
			std::lock_guard<std::mutex> lock(pipe->mutex);
			closesocket(pipe->sock);
			pipe->sock = INVALID_SOCKET;
		}
		channel->close();
	}).detach();
}

} // namespace

bool CarriesEverything()
{
	return false;
}

bool IsPeer(const NETADDRESS_s &address)
{
	std::lock_guard<std::mutex> lock(g_mutex);
	return !g_peers.empty() && g_peers.count(PeerKey(address)) > 0;
}

bool Send(const NETADDRESS_s &address, const unsigned char *bytes, int length)
{
	std::shared_ptr<rtc::DataChannel> game;
	{
		std::lock_guard<std::mutex> lock(g_mutex);
		if (g_peers.empty()) return false;
		const auto found = g_peers.find(PeerKey(address));
		if (found == g_peers.end()) return false;
		game = found->second->game;
	}
	// [rc4l] A datagram for a browser whose channel is closing is dropped, as UDP would drop it.
	if (game && game->isOpen())
	{
		try { game->send(reinterpret_cast<const std::byte *>(bytes), static_cast<size_t>(length)); }
		catch (const std::exception &) {}
	}
	return true;
}

void HandleOffer(uint32_t requestId, const char *sdp, const NETADDRESS_s &registry)
{
	const int port = ComputeWebRtcPort(NETWORK_GetLocalPort());
	if (port == 0)
	{
		Printf("WebRTC: game port %d leaves no port for browser players.\n", NETWORK_GetLocalPort());
		return;
	}
	{
		std::lock_guard<std::mutex> lock(g_mutex);
		if (g_connections.size() >= kMaxConnections)
		{
			LogLocked("WebRTC: a browser's offer was refused, with too many browsers connecting at once.\n");
			return;
		}
	}
	if (!g_loggerReady)
	{
		rtc::InitLogger(rtc::LogLevel::Warning, [](rtc::LogLevel, std::string message) {
			std::lock_guard<std::mutex> lock(g_libLogMutex);
			if (g_libLog.size() < kMaxLogLines) g_libLog.push_back("WebRTC: " + message + "\n");
		});
		g_loggerReady = true;
	}

	rtc::Configuration config;
	// [rc4l] The registry answers STUN on its own port, which is how this server learns the public address it puts in the answer.
	try { config.iceServers.emplace_back("stun:" + Describe(registry)); }
	catch (const std::exception &e)
	{
		Printf("WebRTC: the registry at %s cannot be asked for STUN (%s).\n", Describe(registry).c_str(), e.what());
		return;
	}
	config.portRangeBegin = config.portRangeEnd = static_cast<uint16_t>(port);
	// [rc4l] A browser sends datagrams and one HTTP request, all far below a wad chunk, so nothing larger is taken from it.
	config.maxMessageSize = kWadChunk;
	config.enableIceUdpMux = true;
	if (NETWORK_GetBoundInAddr() != INADDR_ANY)
	{
		in_addr bound;
		bound.s_addr = NETWORK_GetBoundInAddr();
		char text[INET_ADDRSTRLEN];
		if (inet_ntop(AF_INET, &bound, text, sizeof text) != nullptr) config.bindAddress = std::string(text);
	}

	std::shared_ptr<Connection> connection = std::make_shared<Connection>();
	connection->startedMs = I_MSTime();
	try { connection->pc = std::make_shared<rtc::PeerConnection>(config); }
	catch (const std::exception &e)
	{
		Printf("WebRTC: could not listen for browser players on UDP port %d (%s).\n", port, e.what());
		return;
	}
	std::weak_ptr<Connection> weak = connection;
	connection->pc->onGatheringStateChange([weak, requestId, registry](rtc::PeerConnection::GatheringState state) {
		std::shared_ptr<Connection> c = weak.lock();
		if (!c || state != rtc::PeerConnection::GatheringState::Complete) return;
		const std::optional<rtc::Description> answer = c->pc->localDescription();
		if (!answer) return;
		std::lock_guard<std::mutex> lock(g_mutex);
		g_answers.push_back({ requestId, std::string(*answer), registry });
	});
	connection->pc->onDataChannel([weak](std::shared_ptr<rtc::DataChannel> channel) {
		std::shared_ptr<Connection> c = weak.lock();
		if (!c) return;
		if (channel->label() == "wad")
		{
			WadChannelOpened(c->pc, channel);
			return;
		}
		if (channel->label() != "game") return;
		// [rc4l] One game channel per browser, so a second can neither swap the first out from under Send nor join the browser twice.
		bool second = false;
		{
			std::lock_guard<std::mutex> lock(g_mutex);
			second = (c->game != nullptr);
			if (!second) c->game = channel;
		}
		if (second)
		{
			channel->close();
			return;
		}
		GameChannelOpened(c);
	});
	connection->pc->onStateChange([weak](rtc::PeerConnection::State state) {
		std::shared_ptr<Connection> c = weak.lock();
		if (!c) return;
		if (state == rtc::PeerConnection::State::Failed || state == rtc::PeerConnection::State::Closed || state == rtc::PeerConnection::State::Disconnected)
		{
			std::lock_guard<std::mutex> lock(g_mutex);
			c->ended = true;
		}
	});
	try { connection->pc->setRemoteDescription(rtc::Description(sdp, rtc::Description::Type::Offer)); }
	catch (const std::exception &e)
	{
		Printf("WebRTC: a browser's offer could not be read (%s).\n", e.what());
		return;
	}
	std::lock_guard<std::mutex> lock(g_mutex);
	g_connections.push_back(connection);
}

void Tick()
{
	std::vector<Answer> answers;
	std::vector<std::string> lines;
	std::vector<std::shared_ptr<Connection>> closing;
	{
		std::lock_guard<std::mutex> lock(g_mutex);
		answers.swap(g_answers);
		lines.swap(g_log);
		const unsigned now = I_MSTime();
		for (size_t i = 0; i < g_connections.size();)
		{
			const std::shared_ptr<Connection> &c = g_connections[i];
			if (c->ended || (!c->open && now - c->startedMs > kOpenTimeoutMs))
			{
				if (c->open) g_peers.erase(c->key);
				closing.push_back(c);
				g_connections.erase(g_connections.begin() + i);
			}
			else ++i;
		}
	}
	{
		std::lock_guard<std::mutex> lock(g_libLogMutex);
		lines.insert(lines.end(), g_libLog.begin(), g_libLog.end());
		g_libLog.clear();
	}
	for (const std::string &line : lines)
		Printf("%s", line.c_str());

	static NETBUFFER_s buffer;
	if (!answers.empty() && buffer.pbData == NULL)
		buffer.Init(MAX_UDP_PACKET, BUFFERTYPE_WRITE);
	for (const Answer &answer : answers)
	{
		buffer.Clear();
		buffer.ByteStream.WriteLong(SERVER_SERVERREGISTRY_WEBRTCANSWER);
		buffer.ByteStream.WriteLong(static_cast<LONG>(answer.requestId));
		buffer.ByteStream.WriteString(answer.sdp.c_str());
		NETWORK_LaunchPacket(&buffer, answer.registry);
	}
	// [rc4l] Closed outside the lock, since closing calls back into the handlers above.
	for (const std::shared_ptr<Connection> &c : closing)
		c->pc->close();
}

void Shutdown()
{
	std::vector<std::shared_ptr<Connection>> closing;
	{
		std::lock_guard<std::mutex> lock(g_mutex);
		closing.swap(g_connections);
		g_peers.clear();
	}
	for (const std::shared_ptr<Connection> &c : closing)
		c->pc->close();
}

}} // namespace zx::webrtc
