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
#include "features/net-session/netrole.h"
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
// [rc4l] How long a server's connection may take to open before it is given up, so the next datagram to that server makes a fresh offer.
const unsigned kOpenWaitMs = 15000;
// [rc4l] How long after a server's connection was last needed before it is closed, time for a goodbye datagram to go out first.
const unsigned kReleaseMs = 2000;
// [rc4l] How long a fetch may go without a byte before it is given up, and how often a stalled one asks whether it was cancelled.
const unsigned kFetchIdleMs = 30000;
const unsigned kFetchPollMs = 250;

struct Registry
{
	std::shared_ptr<rtc::WebSocket> ws;
	NETADDRESS_s address;
	std::vector<std::string> held;
	unsigned failedMs = 0;
	bool failed = false;
};

// [rc4l] One file being fetched: what the channel has delivered, for the worker thread to write out.
struct Fetch
{
	std::mutex mutex;
	std::condition_variable changed;
	std::string received;
	std::shared_ptr<rtc::DataChannel> channel;
	bool closed = false;
};

struct Server
{
	std::shared_ptr<rtc::PeerConnection> pc;
	std::shared_ptr<rtc::DataChannel> game;
	NETADDRESS_s address;
	NETADDRESS_s registry;
	std::vector<std::string> held;
	std::vector<std::weak_ptr<Fetch>> fetches;	// [rc4l] downloads over this connection
	uint32_t requestId = 0;
	bool open = false;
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
	return ComputePeerKey(address.bIsIPv6, address.bIsIPv6 ? address.abIP6 : address.abIP, address.usPort);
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

// [rc4l] Runs task on the main thread after ms, when called from it.
void After(unsigned ms, std::function<void()> task)
{
	emscripten_async_call([](void *arg) {
		std::unique_ptr<std::function<void()>> run(static_cast<std::function<void()> *>(arg));
		(*run)();
	}, new std::function<void()>(std::move(task)), static_cast<int>(ms));
}

// [rc4l] Whether a server's connection is still wanted: by the game joined or joining there, or by a download.
bool Wanted(const Server &server)
{
	for (const std::weak_ptr<Fetch> &fetch : server.fetches)
		if (!fetch.expired()) return true;
	return zx::net::IsClient() && server.address.Compare(CLIENT_GetServerAddress());
}

// [rc4l] Closes and forgets the connection at key a little later, unless it is wanted again by then.
void ReleaseLater(const std::string &key)
{
	After(kReleaseMs, [key]() {
		const std::map<std::string, Server>::iterator found = g_servers.find(key);
		if (found == g_servers.end() || Wanted(found->second)) return;
		if (found->second.pc) found->second.pc->close();
		g_servers.erase(found);
	});
}

// [rc4l] Gives up a connection that cannot carry the game, ending the downloads on it; the entry is replaced on next use, since this may run inside its own callbacks.
void Fail(Server &server, const std::string &why, bool close)
{
	if (!server.failed && !why.empty()) Printf("WebRTC: %s.\n", why.c_str());
	server.failed = true;
	for (const std::weak_ptr<Fetch> &weak : server.fetches)
	{
		const std::shared_ptr<Fetch> fetch = weak.lock();
		if (!fetch) continue;
		std::lock_guard<std::mutex> lock(fetch->mutex);
		fetch->closed = true;
		fetch->changed.notify_all();
	}
	if (close && server.pc) server.pc->close();
	ReleaseLater(PeerKey(server.address));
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
	if (found == g_servers.end() || found->second.requestId != message.requestId || !found->second.pc || found->second.failed) return;
	if (message.kind == SignalKind::Refused)
	{
		Fail(found->second, std::string("the registry did not pass the join on to ") + address.ToString() + " (" + ComputeShownReason(message.body) + ")", true);
		return;
	}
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
		if (message.kind == SignalKind::Answer || message.kind == SignalKind::Refused)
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
	const std::string url = ComputeRegistrySocketUrl(host, port, EM_ASM_INT({ return location.protocol == 'https:' ? 1 : 0; }) != 0);
	if (url.empty())
	{
		// [rc4l] Asked first, since the page's WebSocket throws past any catch here for a plain one from an https page.
		Printf("WebRTC: an https page cannot reach the registry at %s by its address; give it by name.\n", host.c_str());
		failed();
		return nullptr;
	}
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
	server->open = true;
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
	config.iceServers.emplace_back(ComputeUrlHost(host), static_cast<uint16_t>(port));
	rtc::DataChannelInit init;
	init.reliability.unordered = true;
	init.reliability.maxRetransmits = 0u;
	try
	{
		server.pc = std::make_shared<rtc::PeerConnection>(config);
		server.game = server.pc->createDataChannel("game", init);
	}
	catch (const std::exception &e)
	{
		Printf("WebRTC: this browser cannot connect to %s (%s).\n", address.ToString(), e.what());
		g_servers.erase(key);
		return nullptr;
	}
	const uint32_t id = server.requestId;
	server.game->onOpen([key, id]() { Connected(key, id); });
	server.game->onMessage([key, id](rtc::binary data) {
		Server *s = Live(key, id);
		if (s != nullptr) Arrived(s->address, std::string(reinterpret_cast<const char *>(data.data()), data.size()));
	}, [](rtc::string) {});
	// [rc4l] A server that went away closes the channel, which ends the connection at once rather than after the browser's consent checks fail.
	const auto ended = [key, id]() {
		Server *s = Live(key, id);
		if (s != nullptr) Fail(*s, std::string("the connection to ") + s->address.ToString() + " ended", true);
	};
	server.game->onClosed(ended);
	server.game->onError([ended](rtc::string) { ended(); });
	After(kOpenWaitMs, [key, id]() {
		Server *s = Live(key, id);
		if (s != nullptr && !s->open) Fail(*s, std::string("the connection to ") + s->address.ToString() + " did not open in time", true);
	});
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
			Fail(*s, std::string("the connection to ") + s->address.ToString() + " ended", false);
	});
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
		const bool joining = zx::net::IsClient() && address.Compare(CLIENT_GetServerAddress());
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

bool AcceptsBrowsers()
{
	return false;
}

void Leave(const NETADDRESS_s &address)
{
	const std::string key = PeerKey(address);
	RunOnMain([key]() {
		if (g_servers.count(key) > 0) ReleaseLater(key);
	});
}

HttpFileResult FetchFromServer(const NETADDRESS_s &server, const std::string &path, const char *destPath, long long maxBytes,
	HttpFileProgressProc onProgress, void *user)
{
	// [rc4l] Opened first, so a file that cannot be written never has the server send it.
	FILE *out = fopen(destPath, "wb");
	if (out == nullptr) return HttpFileResult::WriteFailed;
	const std::string key = PeerKey(server);
	const std::shared_ptr<Fetch> fetch = std::make_shared<Fetch>();
	RunOnMain([fetch, server, path]() {
		// [rc4l] Built here, since ToString's buffer belongs to the main thread and this is called from a download's own.
		const std::string request = "GET " + path + " HTTP/1.1\r\nHost: " + server.ToString() + "\r\nConnection: close\r\n\r\n";
		Server *s = ServerFor(server);
		std::lock_guard<std::mutex> lock(fetch->mutex);
		// [rc4l] Reliable and in order, as the TCP wad-serve expects.
		try { if (s != nullptr) fetch->channel = s->pc->createDataChannel("wad"); }
		catch (const std::exception &) { fetch->channel.reset(); }
		if (!fetch->channel)
		{
			fetch->closed = true;
			fetch->changed.notify_all();
			return;
		}
		s->fetches.push_back(fetch);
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

	HttpFileResult result = HttpFileResult::NetworkError;
	FetchProgress progress;
	std::chrono::steady_clock::time_point lastByte = std::chrono::steady_clock::now();
	for (;;)
	{
		std::string chunk;
		bool closed = false;
		{
			std::unique_lock<std::mutex> lock(fetch->mutex);
			fetch->changed.wait_for(lock, std::chrono::milliseconds(kFetchPollMs), [&]() { return !fetch->received.empty() || fetch->closed; });
			chunk.swap(fetch->received);
			closed = fetch->closed;
		}
		if (chunk.empty() && !closed)
		{
			if (std::chrono::steady_clock::now() - lastByte >= std::chrono::milliseconds(kFetchIdleMs)) break;
			// [rc4l] Asked between bytes too, so a cancel is seen while the transfer is stalled.
			if (onProgress != nullptr && !onProgress(user, progress.written, progress.contentLength)) { result = HttpFileResult::Cancelled; break; }
			continue;
		}
		lastByte = std::chrono::steady_clock::now();
		std::string body;
		if (!ComputeFetchTake(progress, chunk, maxBytes, body, result)) break;
		if (!body.empty())
		{
			if (fwrite(body.data(), 1, body.size(), out) != body.size()) { result = HttpFileResult::WriteFailed; break; }
			if (onProgress != nullptr && !onProgress(user, progress.written, progress.contentLength)) { result = HttpFileResult::Cancelled; break; }
		}
		if (ComputeFetchOver(progress, closed, result)) break;
	}
	fclose(out);
	if (result != HttpFileResult::Ok) remove(destPath);
	RunOnMain([fetch, key]() {
		if (fetch->channel) fetch->channel->close();
		fetch->channel.reset();
		const std::map<std::string, Server>::iterator found = g_servers.find(key);
		if (found == g_servers.end()) return;
		std::vector<std::weak_ptr<Fetch>> &fetches = found->second.fetches;
		for (size_t i = 0; i < fetches.size();)
		{
			const std::shared_ptr<Fetch> other = fetches[i].lock();
			if (!other || other == fetch) fetches.erase(fetches.begin() + i);
			else ++i;
		}
		ReleaseLater(key);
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

namespace {

// [rc4l] Only a server's own download address, which a browser build gives as its game address, is reachable; a mirror elsewhere answers as a failure so the next source is tried.
HttpFileResult FetchUrl(const char *url, const char *destPath, long long maxBytes, HttpFileProgressProc onProgress, void *user)
{
	std::string authority, path;
	NETADDRESS_s server;
	if (url == nullptr || !ComputeSplitHttpUrl(url, authority, path) || !ComputeIsNumericAddress(authority) || !server.LoadFromString(authority.c_str()))
		return HttpFileResult::NetworkError;
	return FetchFromServer(server, path, destPath, maxBytes, onProgress, user);
}

} // namespace

// [rc4l] features/net and the server browser sit below this feature, so their fetches reach it through what is installed here.
static const bool g_bFetching = (SetBrowserFetcher(FetchUrl), BROWSER_SetFetchesByGameAddress(true), true);

}} // namespace zx::webrtc
