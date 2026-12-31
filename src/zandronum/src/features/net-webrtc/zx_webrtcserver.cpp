// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "networkheaders.h"

#include "features/net-webrtc/zx_webrtc.h"
#include "features/net-webrtc/computation/webrtcpolicy_compute.h"
#include "features/net-transport/recvthread.h"
#include "features/net/computation/hostliteral_compute.h"
#include "features/wad-serve/zx_wadserve.h"

#include "c_console.h"
#include "i_system.h"
#include "network.h"
#include "networkshared.h"
#include "sv_main.h"

#include <rtc/rtc.hpp>

#include <atomic>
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
// [rc4l] Lines printed per window, past which they are only counted, so nobody who can reach the server can fill its console and log.
const unsigned kNotesPerWindow = 10;
const unsigned kNoteWindowMs = 60000;
// [rc4l] Wad channels one browser may have open at once, since each holds a thread and one download is all it needs.
const unsigned kWadChannels = 2;
// [rc4l] The bytes a wad channel passes to wad-serve, the most a request may be, so a browser can never fill the loopback socket and stall libdatachannel's threads.
const size_t kWadRequestBytes = 8 * 1024;
// [rc4l] How long after closing a connection libdatachannel may still hold the browser port, before asking the system whether it is free means anything.
const unsigned kPortSettleMs = 5000;

struct Connection
{
	std::shared_ptr<rtc::PeerConnection> pc;
	std::shared_ptr<rtc::DataChannel> game;
	unsigned startedMs = 0;
	std::atomic<unsigned> lastHeardMs{0};	// [rc4l] when its game channel last carried a datagram
	std::atomic<unsigned> wadChannels{0};
	bool open = false;
	bool ended = false;
	bool removed = false;		// [rc4l] dropped by Tick, so a game channel opening late cannot bring it back
	std::string key;			// [rc4l] PeerKey of the browser's address once its game channel opened
	std::string label;			// [rc4l] that address as text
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
bool g_loggerReady = false;
// [rc4l] Lines for the console, under a lock of their own since libdatachannel logs from inside calls made with g_mutex held.
std::mutex g_noteMutex;
std::vector<std::string> g_notes;
RelayWindow g_noteWindow;
unsigned g_notesLeftOut = 0;
// [rc4l] The main thread's view of the browser port, which another program may hold.
bool g_portTaken = false;
bool g_closedAny = false;
unsigned g_lastClosedMs = 0;

// [rc4l] Milliseconds from a steady clock, wrapping as I_MSTime does, for libdatachannel's threads as well as the main one.
unsigned NowMs()
{
	return static_cast<unsigned>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
}

std::string PeerKey(const NETADDRESS_s &address)
{
	return ComputePeerKey(address.bIsIPv6, address.bIsIPv6 ? address.abIP6 : address.abIP, address.usPort);
}

// [rc4l] Holds a line for the console from any thread, within the window's limit.
void Note(const std::string &line)
{
	std::lock_guard<std::mutex> lock(g_noteMutex);
	if (!ComputeTakeRelayToken(g_noteWindow, NowMs(), kNotesPerWindow, kNoteWindowMs))
	{
		++g_notesLeftOut;
		return;
	}
	if (g_notesLeftOut > 0) g_notes.push_back("WebRTC: " + std::to_string(g_notesLeftOut) + " more lines were left out.\n");
	g_notesLeftOut = 0;
	g_notes.push_back(line);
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
		Note("WebRTC: a browser's game channel opened with no address to know it by, so it is closed.\n");
		std::lock_guard<std::mutex> lock(g_mutex);
		connection->ended = true;
		return;
	}
	{
		std::lock_guard<std::mutex> lock(g_mutex);
		if (connection->removed) return;
		connection->from = from;
		connection->fromLength = fromLength;
		connection->key = PeerKey(address);
		connection->label = Describe(address);
		connection->lastHeardMs = NowMs();
		connection->open = true;
		g_peers[connection->key] = connection;
	}
	Note("WebRTC: a browser joined from " + Describe(address) + ".\n");
	std::weak_ptr<Connection> weak = connection;
	connection->game->onMessage([weak](rtc::binary data) {
		std::shared_ptr<Connection> c = weak.lock();
		if (!c) return;
		c->lastHeardMs = NowMs();
		zx::nettransport::QueueDatagram(reinterpret_cast<const unsigned char *>(data.data()), static_cast<int>(data.size()), &c->from, c->fromLength);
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
void WadChannelOpened(const std::shared_ptr<Connection> &connection, const std::shared_ptr<rtc::DataChannel> &channel)
{
	if (++connection->wadChannels > kWadChannels)
	{
		--connection->wadChannels;
		channel->close();
		return;
	}
	sockaddr_storage from;
	int fromLength = 0;
	NETADDRESS_s address;
	SOCKET ours, theirs;
	if (!RemoteAddress(*connection->pc, from, fromLength, address) || !LoopbackPair(ours, theirs))
	{
		--connection->wadChannels;
		channel->close();
		return;
	}
	unsigned char four[4];
	ComputeCountedAddress(address.bIsIPv6, address.bIsIPv6 ? address.abIP6 : address.abIP, four);
	unsigned long counted = 0;
	memcpy(&counted, four, 4);
	// [rc4l] The socket is closed once, by the pump, so a callback after that cannot reach a handle the system has since given to something else.
	struct Pipe { std::mutex mutex; SOCKET sock; size_t passed = 0; };
	const std::shared_ptr<Pipe> pipe = std::make_shared<Pipe>();
	pipe->sock = ours;
	const std::weak_ptr<rtc::DataChannel> weakChannel = channel;
	channel->onMessage([pipe, weakChannel](rtc::binary data) {
		bool tooMuch = false;
		{
			std::lock_guard<std::mutex> lock(pipe->mutex);
			if (pipe->sock == INVALID_SOCKET) return;
			tooMuch = pipe->passed + data.size() > kWadRequestBytes;
			if (!tooMuch)
			{
				pipe->passed += data.size();
				send(pipe->sock, reinterpret_cast<const char *>(data.data()), static_cast<int>(data.size()), 0);
			}
		}
		const std::shared_ptr<rtc::DataChannel> c = weakChannel.lock();
		if (tooMuch && c) c->close();
	}, [](rtc::string) {});
	channel->onClosed([pipe]() {
		std::lock_guard<std::mutex> lock(pipe->mutex);
		if (pipe->sock != INVALID_SOCKET) shutdown(pipe->sock, 2);
	});
	const std::string label = Describe(address);
	const std::weak_ptr<Connection> weakConnection = connection;
	std::thread([pipe, ours, theirs, counted, label, channel, weakConnection]() {
		// [rc4l] Handed over on this thread, since wad-serve's refusal waits on the socket and libdatachannel's threads carry every browser's game.
		if (zx::wadserve::ServeAdopted(static_cast<uintptr_t>(theirs), counted, label))
		{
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
		}
		{
			std::lock_guard<std::mutex> lock(pipe->mutex);
			closesocket(pipe->sock);
			pipe->sock = INVALID_SOCKET;
		}
		channel->close();
		const std::shared_ptr<Connection> c = weakConnection.lock();
		if (c) --c->wadChannels;
	}).detach();
}

// [rc4l] Whether a test socket of family binds port on address (a dual-stack one when family is AF_INET6), so nothing else holds it there.
bool BindsFree(int family, int port, ULONG address)
{
	const SOCKET probe = socket(family, SOCK_DGRAM, IPPROTO_UDP);
	if (probe == INVALID_SOCKET) return true;
	sockaddr_storage storage;
	memset(&storage, 0, sizeof storage);
	int length;
	if (family == AF_INET6)
	{
		int off = 0;
		setsockopt(probe, IPPROTO_IPV6, IPV6_V6ONLY, reinterpret_cast<const char *>(&off), sizeof off);
		sockaddr_in6 &v6 = reinterpret_cast<sockaddr_in6 &>(storage);
		v6.sin6_family = AF_INET6;
		v6.sin6_addr = in6addr_any;
		v6.sin6_port = htons(static_cast<unsigned short>(port));
		length = sizeof v6;
	}
	else
	{
		sockaddr_in &v4 = reinterpret_cast<sockaddr_in &>(storage);
		v4.sin_family = AF_INET;
		v4.sin_addr.s_addr = address;
		v4.sin_port = htons(static_cast<unsigned short>(port));
		length = sizeof v4;
	}
	const bool free = bind(probe, reinterpret_cast<sockaddr *>(&storage), length) == 0;
	closesocket(probe);
	return free;
}

// [rc4l] Whether no other program holds port in either family libjuice may bind it in, since Windows lets an IPv4 socket share a port a dual-stack one holds and so take that program's IPv4 traffic.
bool PortFree(int port)
{
	const ULONG bound = NETWORK_GetBoundInAddr();
	if (bound == INADDR_ANY && !BindsFree(AF_INET6, port, bound)) return false;
	return BindsFree(AF_INET, port, bound);
}

// [rc4l] Main thread: whether the browser port can be had, which is so while our own connections hold it, and is asked of the system otherwise once libdatachannel has let it go.
bool PortUsable(int port)
{
	{
		std::lock_guard<std::mutex> lock(g_mutex);
		if (!g_connections.empty()) return true;
	}
	if (g_closedAny && NowMs() - g_lastClosedMs < kPortSettleMs) return !g_portTaken;
	const bool usable = PortFree(port);
	if (!usable && !g_portTaken) Note("WebRTC: UDP port " + std::to_string(port) + " is taken by another program, so browser players cannot join this server.\n");
	g_portTaken = !usable;
	return usable;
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

void Leave(const NETADDRESS_s &)
{
}

bool AcceptsBrowsers()
{
	const int port = ComputeWebRtcPort(NETWORK_GetLocalPort());
	return port != 0 && PortUsable(port);
}

void HandleOffer(uint32_t requestId, const char *sdp, const NETADDRESS_s &registry)
{
	const int port = ComputeWebRtcPort(NETWORK_GetLocalPort());
	if (port == 0)
	{
		Note("WebRTC: game port " + std::to_string(NETWORK_GetLocalPort()) + " leaves no port for browser players.\n");
		return;
	}
	if (!PortUsable(port)) return;
	{
		std::lock_guard<std::mutex> lock(g_mutex);
		if (g_connections.size() >= kMaxConnections)
		{
			Note("WebRTC: a browser's offer was refused, with too many browsers connecting at once.\n");
			return;
		}
	}
	if (!g_loggerReady)
	{
		// [rc4l] Errors only, and within the same limit, since anyone can send the browser port junk that libdatachannel reports.
		rtc::InitLogger(rtc::LogLevel::Error, [](rtc::LogLevel, std::string message) { Note("WebRTC: " + message + "\n"); });
		g_loggerReady = true;
	}

	rtc::Configuration config;
	// [rc4l] The registry answers STUN on its own port, and asked by name rather than at the one address this offer came from, it tells this server both its public IPv4 and IPv6 addresses.
	char registryHost[256];
	ClassifyHost(fua_serverregistry_host, registryHost, sizeof registryHost);
	config.iceServers.emplace_back(registryHost, ntohs(registry.usPort));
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
	connection->startedMs = NowMs();
	try { connection->pc = std::make_shared<rtc::PeerConnection>(config); }
	catch (const std::exception &e)
	{
		Note("WebRTC: could not listen for browser players on UDP port " + std::to_string(port) + " (" + e.what() + ").\n");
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
			WadChannelOpened(c, channel);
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
		Note(std::string("WebRTC: a browser's offer could not be read (") + e.what() + ").\n");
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
	std::vector<std::string> idle;
	const unsigned now = NowMs();
	{
		std::lock_guard<std::mutex> lock(g_mutex);
		answers.swap(g_answers);
		for (size_t i = 0; i < g_connections.size();)
		{
			const std::shared_ptr<Connection> c = g_connections[i];
			const ConnectionEnd end = ComputeConnectionEnd(c->ended, c->open, c->startedMs, c->lastHeardMs, c->wadChannels, now);
			if (end == ConnectionEnd::Keep)
			{
				++i;
				continue;
			}
			if (end == ConnectionEnd::Idle) idle.push_back(c->label);
			// [rc4l] Only its own entry, since a newer connection from the same address may have taken the key.
			const std::map<std::string, std::shared_ptr<Connection>>::iterator peer = g_peers.find(c->key);
			if (c->open && peer != g_peers.end() && peer->second == c) g_peers.erase(peer);
			c->removed = true;
			closing.push_back(c);
			g_connections.erase(g_connections.begin() + i);
		}
	}
	for (const std::string &label : idle)
		Note("WebRTC: closed the connection from " + label + ", which had gone a minute without a word.\n");
	if (!closing.empty())
	{
		g_closedAny = true;
		g_lastClosedMs = now;
	}
	{
		std::lock_guard<std::mutex> lock(g_noteMutex);
		lines.swap(g_notes);
	}
	for (const std::string &line : lines)
		Printf("%s", line.c_str());

	for (const Answer &answer : answers)
		SERVER_SendWebRtcAnswer(answer.requestId, answer.sdp.c_str(), answer.registry);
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

// [rc4l] The registry sits below this feature, so its tick and announce reach Tick and AcceptsBrowsers through the listener installed here.
static const bool g_bRegistryListening = (SERVER_SERVERREGISTRY_SetBrowserListener(Tick, AcceptsBrowsers), true);

}} // namespace zx::webrtc
