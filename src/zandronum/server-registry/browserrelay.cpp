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

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace {

using namespace zx::webrtc;

static_assert(kLauncherServerChallenge == LAUNCHER_SERVER_CHALLENGE, "the browser route's launcher query is networkshared.h's");
static_assert(kLauncherRegistryChallenge == LAUNCHER_SERVERREGISTRY_CHALLENGE, "the browser route's list query is networkshared.h's");
static_assert(kServerLauncherChallenge == SERVER_LAUNCHER_CHALLENGE && kServerLauncherSegmented == SERVER_LAUNCHER_CHALLENGE_SEGMENTED
	&& kServerLauncherIgnoring == SERVER_LAUNCHER_IGNORING && kServerLauncherBanned == SERVER_LAUNCHER_BANNED, "the launcher replies passed back are networkshared.h's");

// [rc4l] Browsers connected at once, past which a new one is closed as it opens.
const size_t kMaxBrowsers = 1024;
// [rc4l] Launcher queries one browser may have relayed per window, room for a refresh of a long list.
const unsigned kRelayPerBrowser = 600;
const unsigned kRelayBrowserWindowMs = 30000;
// [rc4l] How long a browser waits on a server's launcher reply, and on its answer to an offer.
const long long kReplyWaitMs = 4000;
const long long kOfferWaitMs = 15000;
// [rc4l] Offers one browser may have waiting at once.
const unsigned kOffersPerBrowser = 4;
// [rc4l] WebSockets one source may hold at once, and offers it may send per window, so one machine can neither fill the registry nor keep every server's browser slots busy.
const unsigned kSocketsPerSource = 16;
const unsigned kOffersPerSource = 10;
const unsigned kOfferSourceWindowMs = 30000;

struct Browser
{
	std::shared_ptr<rtc::WebSocket> ws;
	RelayWindow relays;
	std::string source;		// [rc4l] ComputeSourceKey of where it came from, once open
	bool closed = false;
	bool refused = false;	// [rc4l] past the registry's room or its source's share, for the main loop to close
};

struct Waiting
{
	uint32_t connection;
	uint32_t time;			// [rc4l] the query's time, which the server's reply echoes
	long long untilMs;
	bool receiving;			// [rc4l] given a segmented reply's first piece, so its later pieces too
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
std::map<std::string, RelayWindow> g_sourceOffers;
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

// [rc4l] Tells a browser its offer was not passed on, and why, so it stops waiting for an answer.
void Refuse(uint32_t connection, const SignalMessage &offer, const char *why)
{
	SignalMessage message;
	message.kind = SignalKind::Refused;
	message.address = offer.address;
	message.requestId = offer.requestId;
	message.body = why;
	SendSignal(connection, message);
}

// [rc4l] The source a socket counts under: the address the proxy beside the registry wrote in its path, else the one it came from.
std::string SourceOf(const rtc::WebSocket &ws)
{
	const std::optional<std::string> remote = ws.remoteAddress();
	const std::string host = remote ? ComputeRemoteHost(*remote) : std::string();
	NETADDRESS_s address;
	if (!ComputeIsNumericAddress(host) || !address.LoadFromString(host.c_str())) return "?" + host;
	const std::optional<std::string> path = ws.path();
	if (path && ComputeIsProxyAddress(address.bIsIPv6, address.bIsIPv6 ? address.abIP6 : address.abIP))
	{
		const std::string from = ComputeForwardedFrom(*path);
		NETADDRESS_s forwarded;
		if (ComputeIsNumericAddress(from) && forwarded.LoadFromString(from.c_str())) address = forwarded;
	}
	return ComputeSourceKey(address.bIsIPv6, address.bIsIPv6 ? address.abIP6 : address.abIP);
}

// [rc4l] A datagram a browser sent: to the registry itself when it names no address, else a launcher query for a listed server.
void HandleDatagram(uint32_t connection, Browser &browser, const SignalMessage &message)
{
	const unsigned char *body = reinterpret_cast<const unsigned char *>(message.body.data());
	const int length = static_cast<int>(message.body.size());
	unsigned char head[64];
	const int headLength = NETWORK_DecodeHead(body, length, head, sizeof head);
	const int32_t firstLong = ComputeFirstLong(head, static_cast<size_t>(headLength));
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
	uint32_t time = 0;
	if (!ComputeLauncherQueryTime(head, static_cast<size_t>(headLength), time)) return;
	const long long now = NowMs();
	const std::string key = Key(server);
	if (!ComputeTakeRelayToken(browser.relays, now, kRelayPerBrowser, kRelayBrowserWindowMs)) return;
	if (!ComputeTakeRelayToken(g_serverWindows[key], now, kRelayPerServer, kRelayServerWindowMs)) return;

	std::vector<Waiting> &waiting = g_waiting[key];
	bool known = false;
	for (Waiting &w : waiting)
		if (w.connection == connection && w.time == time) { w.untilMs = now + kReplyWaitMs; known = true; }
	if (!known) waiting.push_back({ connection, time, now + kReplyWaitMs, false });
	NETWORK_SendRaw(body, length, server);
}

// [rc4l] A browser's offer to join a listed server, passed on with an id of the registry's own for the answer to come back under.
void HandleOffer(uint32_t connection, Browser &browser, const SignalMessage &message)
{
	NETADDRESS_s server;
	if (!ComputeIsNumericAddress(message.address) || !server.LoadFromString(message.address.c_str())) return;
	if (!SERVERREGISTRY_IsListed(server))
	{
		Refuse(connection, message, "it is not listed");
		return;
	}
	// [rc4l] A server that predates browsers would take the offer for junk and ignore the registry for ten seconds.
	if (!SERVERREGISTRY_TakesBrowsers(server))
	{
		Refuse(connection, message, "it does not take browser players");
		return;
	}
	// [rc4l] A server reads a string of at most MAX_NETWORK_STRING, so a longer offer could only arrive cut short.
	if (message.body.size() >= MAX_NETWORK_STRING)
	{
		Refuse(connection, message, "the offer is too long");
		return;
	}
	unsigned waiting = 0;
	for (const auto &offer : g_offers)
		if (offer.second.connection == connection) ++waiting;
	if (waiting >= kOffersPerBrowser)
	{
		Refuse(connection, message, "too many joins at once");
		return;
	}
	if (!ComputeTakeRelayToken(g_sourceOffers[browser.source], NowMs(), kOffersPerSource, kOfferSourceWindowMs))
	{
		Refuse(connection, message, "too many joins from this address");
		return;
	}

	const uint32_t id = g_nextOffer++;
	if (g_nextOffer == 0) g_nextOffer = 1;
	g_offers[id] = { connection, message.requestId, Key(server), NowMs() + kOfferWaitMs };
	if (g_offerBuffer.pbData == NULL) g_offerBuffer.Init(MAX_UDP_PACKET, BUFFERTYPE_WRITE);
	g_offerBuffer.Clear();
	g_offerBuffer.ByteStream.WriteByte(SERVERREGISTRY_WEBRTCOFFER);
	g_offerBuffer.ByteStream.WriteLong(static_cast<LONG>(id));
	g_offerBuffer.ByteStream.WriteString(message.body.c_str());
	NETWORK_LaunchPacket(&g_offerBuffer, server);
}

void OnMessage(uint32_t connection, const rtc::binary &data)
{
	SignalMessage message;
	if (!ComputeDecodeSignal(std::string(reinterpret_cast<const char *>(data.data()), data.size()), message)) return;
	std::lock_guard<std::mutex> lock(g_mutex);
	const std::map<uint32_t, Browser>::iterator found = g_browsers.find(connection);
	if (found == g_browsers.end() || found->second.closed) return;
	if (message.kind == SignalKind::Datagram) HandleDatagram(connection, found->second, message);
	else if (message.kind == SignalKind::Offer) HandleOffer(connection, found->second, message);
}

void OnClient(std::shared_ptr<rtc::WebSocket> ws)
{
	uint32_t connection = 0;
	{
		std::lock_guard<std::mutex> lock(g_mutex);
		connection = g_nextConnection++;
		if (g_nextConnection == 0) g_nextConnection = 1;
		g_browsers[connection].ws = ws;
	}
	// [rc4l] The handlers are set outside the lock, since libdatachannel runs one inside its setter when its event came first, and each takes the lock.
	// [rc4l] Counted once open, when its path is known, and refused past the registry's room or its source's share; closing it any earlier would only mark it closing.
	// [rc4l] A refused one is closed by the main loop, since closing it in here can make libdatachannel free the transport that is running this callback.
	ws->onOpen([connection]() {
		std::lock_guard<std::mutex> lock(g_mutex);
		const std::map<uint32_t, Browser>::iterator found = g_browsers.find(connection);
		if (found == g_browsers.end() || found->second.closed) return;
		found->second.source = SourceOf(*found->second.ws);
		size_t held = 0;
		unsigned same = 0;
		for (const auto &browser : g_browsers)
		{
			if (browser.second.closed) continue;
			++held;
			if (browser.second.source == found->second.source) ++same;
		}
		if (held <= kMaxBrowsers && same <= kSocketsPerSource) return;
		found->second.closed = true;
		found->second.refused = true;
	});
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
	// [rc4l] Off, since anyone can reach this port and libdatachannel logs each bad request, which would let them fill the log.
	rtc::InitLogger( rtc::LogLevel::None );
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

bool RELAY_ForwardServerReply( const NETADDRESS_s &from, const unsigned char *raw, int length, const unsigned char *decoded, size_t decodedLength )
{
	// [rc4l] Every launcher reply stops here, since the registry asks none itself and takes an unknown command for a flood, which would shut out that server's announces.
	if ( ComputeIsLauncherReply( ComputeFirstLong( decoded, decodedLength )) == false )
		return false;
	const std::map<std::string, std::vector<Waiting>>::iterator found = g_waiting.find( Key( from ));
	LauncherReplyTag tag;
	if (( found == g_waiting.end( )) || ( ComputeLauncherReplyTag( decoded, decodedLength, tag ) == false ))
		return true;

	SignalMessage message;
	message.kind = SignalKind::Datagram;
	message.address = found->first;
	message.body.assign( reinterpret_cast<const char *>( raw ), static_cast<size_t>( length ));
	const long long now = NowMs( );
	std::vector<uint32_t> sent;
	std::vector<Waiting> &waiting = found->second;
	for ( size_t i = 0; i < waiting.size( ); )
	{
		Waiting &w = waiting[i];
		// [rc4l] Only to the browser that asked, by the time its query carried, so nobody is handed another's reply or a ping that is not theirs.
		if (( w.untilMs < now ) || ( tag.timed ? ( w.time != tag.time ) : !w.receiving ))
		{
			++i;
			continue;
		}
		if ( std::find( sent.begin( ), sent.end( ), w.connection ) == sent.end( ))
		{
			SendSignal( w.connection, message );
			sent.push_back( w.connection );
		}
		if ( tag.more )
		{
			w.receiving = true;
			++i;
		}
		else
			waiting.erase( waiting.begin( ) + i );
	}
	return true;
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
	g_offers.erase( found );
}

void RELAY_Expire( void )
{
	// [rc4l] Refused sockets are closed and closed ones let go outside the lock, since closing one may call back into the handlers above.
	std::vector<std::shared_ptr<rtc::WebSocket>> refused;
	std::vector<std::shared_ptr<rtc::WebSocket>> closing;
	{
		std::lock_guard<std::mutex> lock( g_mutex );
		const long long now = NowMs( );
		for ( std::map<uint32_t, Browser>::iterator it = g_browsers.begin( ); it != g_browsers.end( ); )
		{
			if ( it->second.refused )
			{
				refused.push_back( it->second.ws );
				it->second.refused = false;
			}
			// [rc4l] Let go only once libdatachannel has closed it, since letting go of the last hold on an unclosed socket closes it on this thread while libdatachannel's own threads may still be in its callbacks.
			if ( it->second.closed && ( it->second.ws->readyState( ) == rtc::WebSocket::State::Closed ))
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
		for ( std::map<std::string, RelayWindow>::iterator it = g_sourceOffers.begin( ); it != g_sourceOffers.end( ); )
		{
			if ( now - it->second.startMs > static_cast<long long>( kOfferSourceWindowMs ))
				it = g_sourceOffers.erase( it );
			else
				++it;
		}
	}
	for ( const std::shared_ptr<rtc::WebSocket> &ws : refused )
		ws->close( );
}
