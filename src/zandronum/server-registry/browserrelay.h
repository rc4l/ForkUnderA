// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Browsers' door into the registry: a WebSocket each, carrying the datagrams they trade with the registry, the launcher queries it relays to listed servers, and their offers to join one.

#ifndef BROWSERRELAY_H
#define BROWSERRELAY_H

#include <cstddef>
#include <cstdint>
#include <mutex>

struct NETADDRESS_s;

// [rc4l] Held by the main loop whenever it is not waiting on its sockets, and by the WebSocket threads while they handle a browser, so the registry runs one thing at a time as it always has.
std::mutex &RELAY_Mutex( );

// [rc4l] Listens for browsers on TCP port, where the registry's HTTPS proxy sends them.
bool RELAY_Start( unsigned short port, const char *pszBindAddress );

// [rc4l] Whether address is a browser's stand-in, and which connection it names.
bool RELAY_IsBrowser( const NETADDRESS_s &address, uint32_t &connection );

// [rc4l] Sends a datagram the registry wrote to the browser on connection.
void RELAY_SendToBrowser( uint32_t connection, const unsigned char *bytes, int length );

// [rc4l] Passes a server's launcher reply, raw and decoded, on to the browser whose query it answers; false for anything else, leaving it to the registry.
bool RELAY_ForwardServerReply( const NETADDRESS_s &from, const unsigned char *raw, int length, const unsigned char *decoded, size_t decodedLength );

// [rc4l] Passes a server's answer to the browser whose offer the registry relayed under offerId.
void RELAY_ServerAnswered( const NETADDRESS_s &from, uint32_t offerId, const char *pszSdp );

// [rc4l] Forgets launcher queries and offers that have waited too long.
void RELAY_Expire( void );

#endif // BROWSERRELAY_H
