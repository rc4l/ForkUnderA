// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] A browser build's whole transport: datagrams to a registry and the launcher queries it relays go over the registry's WebSocket, and a joined server's over a WebRTC data channel to it.

#include "networkheaders.h"

#include "features/net-webrtc/zx_webrtc.h"
#include "features/net-webrtc/zx_webrtcfetch.h"
#include "features/net-webrtc/computation/httpresponse_compute.h"
#include "features/net-webrtc/computation/signal_compute.h"
#include "features/net-webrtc/computation/webrtcpolicy_compute.h"
#include "features/net-transport/recvthread.h"
#include "features/server-browser/browser.h"

#include "c_console.h"
#include "cl_main.h"
#include "i_system.h"
#include "network.h"
#include "networkshared.h"

#include <emscripten.h>
#include <emscripten/threading.h>
#include <rtc/rtc.hpp>

#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace zx { namespace webrtc {

namespace {

// [rc4l] Datagrams held for a channel or socket still opening, past which the oldest are dropped as UDP would drop them.
const size_t kMaxHeld = 64;
// [rc4l] How long after a registry's WebSocket failed before it is tried again.
const unsigned kRetryMs = 5000;

struct Registry
{
	std::shared_ptr<rtc::WebSocket> ws;
	NETADDRESS_s address;
	std::vector<std::string> held;
	unsigned failedMs = 0;
	bool failed = false;
};

struct Server
{
	std::shared_ptr<rtc::PeerConnection> pc;
	std::shared_ptr<rtc::DataChannel> game;
	NETADDRESS_s address;
	NETADDRESS_s registry;
	std::vector<std::string> held;
	uint32_t requestId = 0;
	bool failed = false;
};

// [rc4l] Every object below lives on the browser's main thread, where its JavaScript runs; other threads reach it through RunOnMain.
std::map<std::string, Registry> g_registries;
std::map<std::string, Server> g_servers;
uint32_t g_nextRequest = 1;

std::mutex g_tasksMutex;
std::vector<std::function<void()>> g_tasks;

std::string PeerKey(const NETADDRESS_s &address)
{
	std::string key(1, address.bIsIPv6 ? '6' : '4');
	if (address.bIsIPv6) key.append(reinterpret_cast<const char *>(address.abIP6), 16);
	else key.append(reinterpret_cast<const char *>(address.abIP), 4);
	key.append(reinterpret_cast<const char *>(&address.usPort), sizeof address.usPort);
	return key;
}

void Hold(std::vector<std::string> &held, const std::string &bytes)
{
	if (held.size() >= kMaxHeld) held.erase(held.begin());
	held.push_back(bytes);
}

// [rc4l] A datagram that arrived, queued for NETWORK_GetPackets as though the socket had read it from address.
void Arrived(const NETADDRESS_s &address, const std::string &bytes)
{
	sockaddr_storage from;
	const int fromLength = address.ToSocketAddress(from, false);
	zx::nettransport::QueueDatagram(reinterpret_cast<const unsigned char *>(bytes.data()), static_cast<int>(bytes.size()), &from, fromLength);
}

void RunTasks(void)
{
	std::vector<std::function<void()>> tasks;
	{
		std::lock_guard<std::mutex> lock(g_tasksMutex);
		tasks.swap(g_tasks);
	}
	for (std::function<void()> &task : tasks)
		task();
}

void SendSignal(Registry &registry, const SignalMessage &message)
{
	const std::string bytes = ComputeEncodeSignal(message);
	if (registry.ws && registry.ws->isOpen()) registry.ws->send(reinterpret_cast<const std::byte *>(bytes.data()), bytes.size());
	else Hold(registry.held, bytes);
}

void Answered(const SignalMessage &message)
{
	NETADDRESS_s address;
	if (!ComputeIsNumericAddress(message.address) || !address.LoadFromString(message.address.c_str())) return;
	const std::map<std::string, Server>::iterator found = g_servers.find(PeerKey(address));
	if (found == g_servers.end() || found->second.requestId != message.requestId || !found->second.pc) return;
	try { found->second.pc->setRemoteDescription(rtc::Description(message.body, rtc::Description::Type::Answer)); }
	catch (const std::exception &e) { Printf("WebRTC: %s's answer could not be read (%s).\n", address.ToString(), e.what()); }
}

// [rc4l] The registry at address's WebSocket, opened on first use and again after a failure has cooled off.
Registry *RegistryFor(const NETADDRESS_s &address)
{
	Registry &registry = g_registries[PeerKey(address)];
	if (registry.ws && !registry.failed) return &registry;
	if (registry.failed && I_MSTime() - registry.failedMs < kRetryMs) return nullptr;

	std::string host;
	int port = 0;
	if (!BROWSER_GetServerRegistryHost(address, host, port))
	{
		Printf("WebRTC: no registry is known at %s.\n", address.ToString());
		return nullptr;
	}
	registry.address = address;
	registry.failed = false;
	registry.ws = std::make_shared<rtc::WebSocket>();
	const std::string key = PeerKey(address);
	registry.ws->onOpen([key]() {
		Registry &r = g_registries[key];
		if (!r.ws) return;
		for (const std::string &bytes : r.held)
			r.ws->send(reinterpret_cast<const std::byte *>(bytes.data()), bytes.size());
		r.held.clear();
	});
	registry.ws->onMessage([key](rtc::binary data) {
		SignalMessage message;
		if (!ComputeDecodeSignal(std::string(reinterpret_cast<const char *>(data.data()), data.size()), message)) return;
		if (message.kind == SignalKind::Answer)
		{
			Answered(message);
			return;
		}
		if (message.kind != SignalKind::Datagram) return;
		NETADDRESS_s from = g_registries[key].address;
		if (!message.address.empty() && (!ComputeIsNumericAddress(message.address) || !from.LoadFromString(message.address.c_str()))) return;
		Arrived(from, message.body);
	}, [](rtc::string) {});
	const auto failed = [key]() {
		Registry &r = g_registries[key];
		r.failed = true;
		r.failedMs = I_MSTime();
	};
	registry.ws->onClosed(failed);
	registry.ws->onError([failed](rtc::string) { failed(); });
	const std::string url = ComputeRegistrySocketUrl(host, port);
	try { registry.ws->open(url); }
	catch (const std::exception &e)
	{
		Printf("WebRTC: could not reach the registry at %s (%s).\n", url.c_str(), e.what());
		failed();
		return nullptr;
	}
	return &registry;
}

// [rc4l] The registry a server was listed by, which relays its launcher queries and its offer.
bool RegistryAddressFor(const NETADDRESS_s &server, NETADDRESS_s &registry)
{
	return BROWSER_GetRegistryForServer(server, registry) || BROWSER_GetServerRegistryAddress(registry);
}

// [rc4l] The connection a callback was made for, or nullptr once it has been replaced or shut down.
Server *Live(const std::string &key, uint32_t requestId)
{
	const std::map<std::string, Server>::iterator found = g_servers.find(key);
	return (found != g_servers.end() && found->second.requestId == requestId) ? &found->second : nullptr;
}

void Connected(const std::string &key, uint32_t requestId)
{
	Server *server = Live(key, requestId);
	if (server == nullptr || !server->game) return;
	Printf("WebRTC: connected to %s.\n", server->address.ToString());
	for (const std::string &bytes : server->held)
		server->game->send(reinterpret_cast<const std::byte *>(bytes.data()), bytes.size());
	server->held.clear();
}

// [rc4l] The connection to the server at address, opened through its registry on first use; nullptr when there is no registry to ask.
Server *ServerFor(const NETADDRESS_s &address)
{
	const std::string key = PeerKey(address);
	std::map<std::string, Server>::iterator found = g_servers.find(key);
	if (found != g_servers.end() && !found->second.failed) return &found->second;

	NETADDRESS_s registryAddress;
	std::string host;
	int port = 0;
	if (!RegistryAddressFor(address, registryAddress) || !BROWSER_GetServerRegistryHost(registryAddress, host, port)) return nullptr;
	Registry *registry = RegistryFor(registryAddress);
	if (registry == nullptr) return nullptr;

	Server &server = g_servers[key];
	server = Server();
	server.address = address;
	server.registry = registryAddress;
	server.requestId = g_nextRequest++;
	rtc::Configuration config;
	// [rc4l] The registry answers STUN on its UDP port, which tells the browser the public address it offers the server.
	config.iceServers.emplace_back(host, static_cast<uint16_t>(port));
	server.pc = std::make_shared<rtc::PeerConnection>(config);
	rtc::DataChannelInit init;
	init.reliability.unordered = true;
	init.reliability.maxRetransmits = 0u;
	server.game = server.pc->createDataChannel("game", init);
	const uint32_t id = server.requestId;
	server.game->onOpen([key, id]() { Connected(key, id); });
	server.game->onMessage([key, id](rtc::binary data) {
		Server *s = Live(key, id);
		if (s != nullptr) Arrived(s->address, std::string(reinterpret_cast<const char *>(data.data()), data.size()));
	}, [](rtc::string) {});
	server.pc->onGatheringStateChange([key, id](rtc::PeerConnection::GatheringState state) {
		Server *s = Live(key, id);
		if (s == nullptr || state != rtc::PeerConnection::GatheringState::Complete || !s->pc) return;
		const std::optional<rtc::Description> offer = s->pc->localDescription();
		Registry *r = RegistryFor(s->registry);
		if (!offer || r == nullptr) return;
		SignalMessage message;
		message.kind = SignalKind::Offer;
		message.address = s->address.ToString();
		message.requestId = s->requestId;
		message.body = ComputeTrimOffer(std::string(*offer));
		SendSignal(*r, message);
	});
	server.pc->onStateChange([key, id](rtc::PeerConnection::State state) {
		Server *s = Live(key, id);
		if (s != nullptr && (state == rtc::PeerConnection::State::Failed || state == rtc::PeerConnection::State::Closed))
		{
			if (!s->failed) Printf("WebRTC: the connection to %s ended.\n", s->address.ToString());
			s->failed = true;
		}
	});
	Printf("WebRTC: asking %s to let this browser in.\n", address.ToString());
	return &server;
}

// [rc4l] Runs task on the browser's main thread, at once when already on it.
void RunOnMain(std::function<void()> task)
{
	if (emscripten_is_main_browser_thread())
	{
		task();
		return;
	}
	{
		std::lock_guard<std::mutex> lock(g_tasksMutex);
		g_tasks.push_back(std::move(task));
	}
	emscripten_async_run_in_main_runtime_thread(EM_FUNC_SIG_V, RunTasks);
}

// [rc4l] One file being fetched: what the channel has delivered, for the worker thread to write out.
struct Fetch
{
	std::mutex mutex;
	std::condition_variable changed;
	std::string received;
	std::shared_ptr<rtc::DataChannel> channel;
	bool closed = false;
};

// [rc4l] How long a fetch may go without a byte before it is given up.
const unsigned kFetchIdleMs = 30000;

} // namespace

bool CarriesEverything()
{
	return true;
}

bool IsPeer(const NETADDRESS_s &)
{
	return false;
}

bool Send(const NETADDRESS_s &address, const unsigned char *bytes, int length)
{
	const std::string datagram(reinterpret_cast<const char *>(bytes), static_cast<size_t>(length));
	RunOnMain([address, datagram]() {
		const std::map<std::string, Server>::iterator found = g_servers.find(PeerKey(address));
		const bool joining = (NETWORK_GetState() == NETSTATE_CLIENT) && address.Compare(CLIENT_GetServerAddress());
		if ((found != g_servers.end() && !found->second.failed) || joining)
		{
			Server *server = ServerFor(address);
			if (server == nullptr) return;
			if (server->game && server->game->isOpen()) server->game->send(reinterpret_cast<const std::byte *>(datagram.data()), datagram.size());
			else Hold(server->held, datagram);
			return;
		}

		SignalMessage message;
		message.kind = SignalKind::Datagram;
		message.body = datagram;
		NETADDRESS_s registryAddress = address;
		if (!BROWSER_IsServerRegistryAddress(address))
		{
			// [rc4l] A launcher query for a server, which its registry passes on.
			if (!RegistryAddressFor(address, registryAddress)) return;
			message.address = address.ToString();
		}
		Registry *registry = RegistryFor(registryAddress);
		if (registry != nullptr) SendSignal(*registry, message);
	});
	return true;
}

void HandleOffer(uint32_t, const char *, const NETADDRESS_s &)
{
}

void Tick()
{
}

HttpFileResult FetchFromServer(const NETADDRESS_s &server, const std::string &path, const char *destPath, long long maxBytes,
	HttpFileProgressProc onProgress, void *user)
{
	const std::shared_ptr<Fetch> fetch = std::make_shared<Fetch>();
	const std::string request = "GET " + path + " HTTP/1.1\r\nHost: " + server.ToString() + "\r\nConnection: close\r\n\r\n";
	RunOnMain([fetch, server, request]() {
		Server *s = ServerFor(server);
		std::lock_guard<std::mutex> lock(fetch->mutex);
		if (s == nullptr)
		{
			fetch->closed = true;
			fetch->changed.notify_all();
			return;
		}
		// [rc4l] Reliable and in order, as the TCP wad-serve expects.
		fetch->channel = s->pc->createDataChannel("wad");
		std::weak_ptr<Fetch> weak = fetch;
		fetch->channel->onOpen([weak, request]() {
			std::shared_ptr<Fetch> f = weak.lock();
			if (f && f->channel) f->channel->send(reinterpret_cast<const std::byte *>(request.data()), request.size());
		});
		fetch->channel->onMessage([weak](rtc::binary data) {
			std::shared_ptr<Fetch> f = weak.lock();
			if (!f) return;
			std::lock_guard<std::mutex> l(f->mutex);
			f->received.append(reinterpret_cast<const char *>(data.data()), data.size());
			f->changed.notify_all();
		}, [](rtc::string) {});
		const auto ended = [weak]() {
			std::shared_ptr<Fetch> f = weak.lock();
			if (!f) return;
			std::lock_guard<std::mutex> l(f->mutex);
			f->closed = true;
			f->changed.notify_all();
		};
		fetch->channel->onClosed(ended);
		fetch->channel->onError([ended](rtc::string) { ended(); });
	});

	FILE *out = fopen(destPath, "wb");
	if (out == nullptr) return HttpFileResult::WriteFailed;
	HttpFileResult result = HttpFileResult::NetworkError;
	std::string head;
	bool haveHead = false;
	long long contentLength = -1, written = 0;
	for (;;)
	{
		std::string chunk;
		bool closed = false;
		{
			std::unique_lock<std::mutex> lock(fetch->mutex);
			fetch->changed.wait_for(lock, std::chrono::milliseconds(kFetchIdleMs), [&]() { return !fetch->received.empty() || fetch->closed; });
			chunk.swap(fetch->received);
			closed = fetch->closed;
		}
		if (chunk.empty() && !closed) break;
		if (!haveHead)
		{
			head += chunk;
			chunk.clear();
			const size_t headEnd = ComputeResponseHeadEnd(head);
			if (headEnd != std::string::npos)
			{
				int status = 0;
				if (!ComputeParseResponseHead(head.substr(0, headEnd), status, contentLength)) break;
				result = ComputeFetchResult(status);
				if (result != HttpFileResult::Ok) break;
				result = HttpFileResult::NetworkError;
				chunk = head.substr(headEnd);
				haveHead = true;
			}
		}
		if (!chunk.empty())
		{
			if (maxBytes > 0 && written + static_cast<long long>(chunk.size()) > maxBytes) { result = HttpFileResult::TooLarge; break; }
			if (fwrite(chunk.data(), 1, chunk.size(), out) != chunk.size()) { result = HttpFileResult::WriteFailed; break; }
			written += static_cast<long long>(chunk.size());
			if (onProgress != nullptr && !onProgress(user, written, contentLength)) { result = HttpFileResult::Cancelled; break; }
		}
		if (haveHead && contentLength >= 0 && written >= contentLength) { result = HttpFileResult::Ok; break; }
		if (closed)
		{
			if (haveHead && contentLength < 0) result = HttpFileResult::Ok;
			break;
		}
	}
	fclose(out);
	if (result != HttpFileResult::Ok) remove(destPath);
	RunOnMain([fetch]() {
		if (fetch->channel) fetch->channel->close();
		fetch->channel.reset();
	});
	return result;
}

void Shutdown()
{
	RunOnMain([]() {
		for (auto &server : g_servers)
			if (server.second.pc) server.second.pc->close();
		for (auto &registry : g_registries)
			if (registry.second.ws) registry.second.ws->close();
		g_servers.clear();
		g_registries.clear();
	});
}

}} // namespace zx::webrtc
