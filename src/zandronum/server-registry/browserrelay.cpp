// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "../src/networkheaders.h"
#include "../src/networkshared.h"
#include "network.h"
#include "main.h"
#include "browserrelay.h"
#include "features/net-webrtc/computation/signal_compute.h"
#include "features/net-webrtc/computation/webrtcpolicy_compute.h"

#include <rtc/rtc.hpp>

#include <chrono>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace {

using namespace zx::webrtc;

static_assert(kLauncherServerChallenge == LAUNCHER_SERVER_CHALLENGE, "the browser route's launcher query is networkshared.h's");
static_assert(kLauncherRegistryChallenge == LAUNCHER_SERVERREGISTRY_CHALLENGE, "the browser route's list query is networkshared.h's");

// [rc4l] Browsers connected at once, past which a new one is closed at the door.
const size_t kMaxBrowsers = 1024;
// [rc4l] Launcher queries one browser may have relayed per window, room for a refresh of a long list.
const unsigned kRelayPerBrowser = 600;
const unsigned kRelayBrowserWindowMs = 30000;
// [rc4l] Launcher queries relayed to one server per second, from every browser together, since the server lets the registry past its own per-address limit.
const unsigned kRelayPerServer = 20;
const unsigned kRelayServerWindowMs = 1000;
// [rc4l] How long a browser waits on a server's launcher reply, and on its answer to an offer.
const long long kReplyWaitMs = 4000;
const long long kOfferWaitMs = 15000;
// [rc4l] Offers one browser may have waiting at once.
const unsigned kOffersPerBrowser = 4;

struct Browser
{
	std::shared_ptr<rtc::WebSocket> ws;
	RelayWindow relays;
	bool closed = false;
};

struct Waiting
{
	uint32_t connection;
	long long untilMs;
};

struct PendingOffer
{
	uint32_t connection;
	uint32_t browserRequest;
	std::string server;
	long long untilMs;
};

std::mutex g_mutex;
std::unique_ptr<rtc::WebSocketServer> g_server;
std::map<uint32_t, Browser> g_browsers;
uint32_t g_nextConnection = 1;
std::map<std::string, std::vector<Waiting>> g_waiting;
std::map<std::string, RelayWindow> g_serverWindows;
std::map<uint32_t, PendingOffer> g_offers;
uint32_t g_nextOffer = 1;
NETBUFFER_s g_offerBuffer;

long long NowMs()
{
	return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

NETADDRESS_s StandIn(uint32_t connection)
{
	NETADDRESS_s address;
	memset(address.abIP, 0, sizeof address.abIP);
	ComputeRelayAddress(connection, address.abIP6);
	address.bIsIPv6 = true;
	address.usPort = 0;
	return address;
}

std::string Key(const NETADDRESS_s &address)
{
	return address.ToString();
}

void SendSignal(uint32_t connection, const SignalMessage &message)
{
	const std::map<uint32_t, Browser>::iterator found = g_browsers.find(connection);
	if (found == g_browsers.end() || found->second.closed) return;
	const std::string bytes = ComputeEncodeSignal(message);
	try { found->second.ws->send(reinterpret_cast<const std::byte *>(bytes.data()), bytes.size()); }
	catch (const std::exception &) {}
}

// [rc4l] A datagram a browser sent: to the registry itself when it names no address, else a launcher query for a listed server.
void HandleDatagram(uint32_t connection, Browser &browser, const SignalMessage &message)
{
	const unsigned char *body = reinterpret_cast<const unsigned char *>(message.body.data());
	const int length = static_cast<int>(message.body.size());
	const long firstLong = NETWORK_DecodeFirstLong(body, length);
	if (message.address.empty())
	{
		if (ComputeBrowserRoute(true, false, firstLong) != BrowserRoute::Registry) return;
		if (NETWORK_InjectPacket(body, length, StandIn(connection)) <= 0) return;
		NETBUFFER_s *buffer = NETWORK_GetNetworkMessageBuffer();
		BYTESTREAM_s *stream = &buffer->ByteStream;
		stream->pbStream = buffer->pbData;
		stream->pbStreamEnd = stream->pbStream + buffer->ulCurrentSize;
		SERVERREGISTRY_ParseCommands(stream);
		return;
	}

	NETADDRESS_s server;
	if (!ComputeIsNumericAddress(message.address) || !server.LoadFromString(message.address.c_str())) return;
	if (ComputeBrowserRoute(false, SERVERREGISTRY_IsListed(server), firstLong) != BrowserRoute::Server) return;
	const long long now = NowMs();
	const std::string key = Key(server);
	if (!ComputeTakeRelayToken(browser.relays, now, kRelayPerBrowser, kRelayBrowserWindowMs)) return;
	if (!ComputeTakeRelayToken(g_serverWindows[key], now, kRelayPerServer, kRelayServerWindowMs)) return;

	std::vector<Waiting> &waiting = g_waiting[key];
	bool known = false;
	for (Waiting &w : waiting)
		if (w.connection == connection) { w.untilMs = now + kReplyWaitMs; known = true; }
	if (!known) waiting.push_back({ connection, now + kReplyWaitMs });
	NETWORK_SendRaw(body, length, server);
}

// [rc4l] A browser's offer to join a listed server, passed on with an id of the registry's own for the answer to come back under.
void HandleOffer(uint32_t connection, const SignalMessage &message)
{
	NETADDRESS_s server;
	if (!ComputeIsNumericAddress(message.address) || !server.LoadFromString(message.address.c_str()) || !SERVERREGISTRY_IsListed(server))
	{
		printf("-> Browser %u: an offer for %s, which is not a listed server.\n", connection, message.address.c_str());
		return;
	}
	// [rc4l] A server reads a string of at most MAX_NETWORK_STRING, so a longer offer could only arrive cut short.
	if (message.body.size() >= MAX_NETWORK_STRING)
	{
		printf("-> Browser %u: an offer of %u bytes, too long to relay.\n", connection, static_cast<unsigned>(message.body.size()));
		return;
	}
	unsigned waiting = 0;
	for (const auto &offer : g_offers)
		if (offer.second.connection == connection) ++waiting;
	if (waiting >= kOffersPerBrowser) return;

	const uint32_t id = g_nextOffer++;
	if (g_nextOffer == 0) g_nextOffer = 1;
	g_offers[id] = { connection, message.requestId, Key(server), NowMs() + kOfferWaitMs };
	if (g_offerBuffer.pbData == NULL) g_offerBuffer.Init(MAX_UDP_PACKET, BUFFERTYPE_WRITE);
	g_offerBuffer.Clear();
	g_offerBuffer.ByteStream.WriteByte(SERVERREGISTRY_WEBRTCOFFER);
	g_offerBuffer.ByteStream.WriteLong(static_cast<LONG>(id));
	g_offerBuffer.ByteStream.WriteString(message.body.c_str());
	NETWORK_LaunchPacket(&g_offerBuffer, server);
	printf("-> Browser %u: an offer relayed to %s.\n", connection, g_offers[id].server.c_str());
}

void OnMessage(uint32_t connection, const rtc::binary &data)
{
	SignalMessage message;
	if (!ComputeDecodeSignal(std::string(reinterpret_cast<const char *>(data.data()), data.size()), message)) return;
	std::lock_guard<std::mutex> lock(g_mutex);
	const std::map<uint32_t, Browser>::iterator found = g_browsers.find(connection);
	if (found == g_browsers.end() || found->second.closed) return;
	if (message.kind == SignalKind::Datagram) HandleDatagram(connection, found->second, message);
	else if (message.kind == SignalKind::Offer) HandleOffer(connection, message);
}

void OnClient(std::shared_ptr<rtc::WebSocket> ws)
{
	std::lock_guard<std::mutex> lock(g_mutex);
	if (g_browsers.size() >= kMaxBrowsers)
	{
		ws->close();
		return;
	}
	const uint32_t connection = g_nextConnection++;
	if (g_nextConnection == 0) g_nextConnection = 1;
	g_browsers[connection].ws = ws;
	ws->onMessage([connection](rtc::binary data) { OnMessage(connection, data); }, [](rtc::string) {});
	const auto closed = [connection]() {
		std::lock_guard<std::mutex> lock(g_mutex);
		const std::map<uint32_t, Browser>::iterator found = g_browsers.find(connection);
		if (found != g_browsers.end()) found->second.closed = true;
	};
	ws->onClosed(closed);
	ws->onError([closed](rtc::string) { closed(); });
}

} // namespace

std::mutex &RELAY_Mutex( )
{
	return g_mutex;
}

bool RELAY_Start( unsigned short port, const char *pszBindAddress )
{
	rtc::InitLogger( rtc::LogLevel::Warning );
	rtc::WebSocketServer::Configuration config;
	config.port = port;
	config.enableTls = false;
	config.maxMessageSize = kSignalMaxBody + kSignalMaxAddress + 6;
	if ( pszBindAddress != NULL )
		config.bindAddress = std::string( pszBindAddress );
	try
	{
		g_server.reset( new rtc::WebSocketServer( config ));
		g_server->onClient( OnClient );
	}
	catch ( const std::exception &e )
	{
		std::fprintf( stderr, "Browsers: could not listen on TCP port %u (%s); browsers cannot reach this registry.\n", port, e.what( ));
		return false;
	}
	std::fprintf( stderr, "Browsers: listening on TCP port %u.\n", port );
	return true;
}

bool RELAY_IsBrowser( const NETADDRESS_s &address, uint32_t &connection )
{
	return address.bIsIPv6 && ComputeRelayConnection( address.abIP6, connection );
}

void RELAY_SendToBrowser( uint32_t connection, const unsigned char *bytes, int length )
{
	SignalMessage message;
	message.kind = SignalKind::Datagram;
	message.body.assign( reinterpret_cast<const char *>( bytes ), static_cast<size_t>( length ));
	SendSignal( connection, message );
}

bool RELAY_ForwardServerReply( const NETADDRESS_s &from, const unsigned char *raw, int length, long lFirstLong )
{
	if ( g_waiting.empty( ))
		return false;
	const bool bLauncherReply = ( lFirstLong == SERVER_LAUNCHER_CHALLENGE ) || ( lFirstLong == SERVER_LAUNCHER_CHALLENGE_SEGMENTED )
		|| ( lFirstLong == SERVER_LAUNCHER_IGNORING ) || ( lFirstLong == SERVER_LAUNCHER_BANNED );
	if ( bLauncherReply == false )
		return false;
	const std::map<std::string, std::vector<Waiting>>::iterator found = g_waiting.find( Key( from ));
	if ( found == g_waiting.end( ))
		return false;

	SignalMessage message;
	message.kind = SignalKind::Datagram;
	message.address = found->first;
	message.body.assign( reinterpret_cast<const char *>( raw ), static_cast<size_t>( length ));
	const long long now = NowMs( );
	bool bForwarded = false;
	for ( const Waiting &w : found->second )
	{
		if ( w.untilMs < now )
			continue;
		SendSignal( w.connection, message );
		bForwarded = true;
	}
	return bForwarded;
}

void RELAY_ServerAnswered( const NETADDRESS_s &from, uint32_t offerId, const char *pszSdp )
{
	const std::map<uint32_t, PendingOffer>::iterator found = g_offers.find( offerId );
	if ( found == g_offers.end( ) || found->second.server != Key( from ) || pszSdp == NULL )
		return;
	SignalMessage message;
	message.kind = SignalKind::Answer;
	message.address = found->second.server;
	message.requestId = found->second.browserRequest;
	message.body = pszSdp;
	SendSignal( found->second.connection, message );
	printf( "-> Browser %u: %s answered its offer.\n", found->second.connection, found->second.server.c_str( ));
	g_offers.erase( found );
}

void RELAY_Expire( void )
{
	// [rc4l] Closed sockets are let go outside the lock, since closing one may call back into the handlers above.
	std::vector<std::shared_ptr<rtc::WebSocket>> closing;
	{
		std::lock_guard<std::mutex> lock( g_mutex );
		const long long now = NowMs( );
		for ( std::map<uint32_t, Browser>::iterator it = g_browsers.begin( ); it != g_browsers.end( ); )
		{
			if ( it->second.closed )
			{
				closing.push_back( it->second.ws );
				it = g_browsers.erase( it );
			}
			else
				++it;
		}
		for ( std::map<std::string, std::vector<Waiting>>::iterator it = g_waiting.begin( ); it != g_waiting.end( ); )
		{
			std::vector<Waiting> &waiting = it->second;
			for ( size_t i = 0; i < waiting.size( ); )
			{
				if ( waiting[i].untilMs < now || g_browsers.count( waiting[i].connection ) == 0 )
					waiting.erase( waiting.begin( ) + i );
				else
					++i;
			}
			if ( waiting.empty( ))
				it = g_waiting.erase( it );
			else
				++it;
		}
		for ( std::map<uint32_t, PendingOffer>::iterator it = g_offers.begin( ); it != g_offers.end( ); )
		{
			if ( it->second.untilMs < now || g_browsers.count( it->second.connection ) == 0 )
				it = g_offers.erase( it );
			else
				++it;
		}
		for ( std::map<std::string, RelayWindow>::iterator it = g_serverWindows.begin( ); it != g_serverWindows.end( ); )
		{
			if ( now - it->second.startMs > static_cast<long long>( kRelayServerWindowMs ))
				it = g_serverWindows.erase( it );
			else
				++it;
		}
	}
}
