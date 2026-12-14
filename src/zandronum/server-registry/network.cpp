//-----------------------------------------------------------------------------
//
// Skulltag Source
// Copyright (C) 2003 Brad Carney
// Copyright (C) 2007-2012 Skulltag Development Team
// All rights reserved.
//
// Redistribution and use in source and binary forms, with or without
// modification, are permitted provided that the following conditions are met:
//
// 1. Redistributions of source code must retain the above copyright notice,
//    this list of conditions and the following disclaimer.
// 2. Redistributions in binary form must reproduce the above copyright notice,
//    this list of conditions and the following disclaimer in the documentation
//    and/or other materials provided with the distribution.
// 3. Neither the name of the Skulltag Development Team nor the names of its
//    contributors may be used to endorse or promote products derived from this
//    software without specific prior written permission.
// 4. Redistributions in any form must be accompanied by information on how to
//    obtain complete source code for the software and any accompanying
//    software that uses the software. The source code must either be included
//    in the distribution or be available for no more than the cost of
//    distribution plus a nominal fee, and must be freely redistributable
//    under reasonable conditions. For an executable file, complete source
//    code means the source code for all modules it contains. It does not
//    include source code for modules or files that typically accompany the
//    major components of the operating system on which the executable file
//    runs.
//
// THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
// AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
// IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
// ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE
// LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
// CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
// SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
// INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
// CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
// ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
// POSSIBILITY OF SUCH DAMAGE.
//
//
//
// Filename: network.cpp
//
// Description: Contains network definitions and functions not specifically
// related to the server or client.
//
//-----------------------------------------------------------------------------

#include "../src/networkheaders.h"
#include "../src/networkshared.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#include <ctype.h>
#include <math.h>

#include "../src/huffman/huffman.h"
#include "network.h"
#include "browserrelay.h"
#include "features/net-webrtc/computation/stun_compute.h"
#include "features/net/computation/v6mapped_compute.h"

//*****************************************************************************
//	VARIABLES

// Buffer that holds the data from the most recently received packet.
static	NETBUFFER_s		g_NetworkMessage;

// Network address that the most recently received packet came from.
static	NETADDRESS_s	g_AddressFrom;

// Our network socket.
static	SOCKET			g_NetworkSocket;

// [rc4l] See network.h. Sends reachability probes from a port nobody announced to.
static	SOCKET			g_ProbeSocket;

// Our local port.
static	USHORT			g_usLocalPort;

// [rc4l] Whether a socket ended up speaking both families. Two things need it: the bind has to hand
// a socket the matching kind of address, and every SEND to a v4 peer has to be dressed as
// ::ffff:a.b.c.d, because an AF_INET6 socket refuses a sockaddr_in outright.
//
// One per socket, not one for the pair. They are allocated separately and either can fall back on
// its own, so a single flag would let whichever was allocated last decide how the other addressed
// every packet it sent.
static	bool			g_bSocketIsDualStack = false;
static	bool			g_bProbeSocketIsDualStack = false;

// Buffer for the Huffman encoding.
static	UCHAR			g_ucHuffmanBuffer[131072];

// [rc4l] The length of the datagram NETWORK_GetPackets last read, for the relay to pass on as it came.
static	int				g_lRawLength = 0;

//*****************************************************************************
//	PROTOTYPES

static	void			network_Error( const char *pszError );
static	SOCKET			network_AllocateSocket( bool &bGotDualStack );
static	bool			network_BindSocketToPort( SOCKET Socket, ULONG ulInAddr, USHORT usPort, bool bReUse, bool bDualStack );

//*****************************************************************************
//	FUNCTIONS

void NETWORK_Construct( USHORT usPort, const char *pszIPAddress )
{
	char			szString[128];
	ULONG			ulArg;
	USHORT			usNewPort;
	NETADDRESS_s	LocalAddress;
	bool			bSuccess;

	// Initialize the Huffman buffer.
	HUFFMAN_Construct( );

#ifdef __WIN32__
	// [BB] Linux doesn't know WSADATA, so this may not be moved outside the ifdef.
	WSADATA			WSAData;
	if ( WSAStartup( 0x0101, &WSAData ))
		network_Error( "Winsock initialization failed!\n" );

	printf( "Winsock initialization succeeded!\n" );
#endif

	ULONG ulInAddr = INADDR_ANY;
	// [BB] An IP was specfied. Check if it's valid and if it is, try to bind our socket to it.
	if ( pszIPAddress )
	{
		ULONG requestedIP = inet_addr( pszIPAddress );
		if ( requestedIP == INADDR_NONE )
		{
			sprintf( szString, "NETWORK_Construct: %s is not a valid IP address\n", pszIPAddress );
			network_Error( szString );
		}
		else
			ulInAddr = requestedIP;
	}

	g_usLocalPort = usPort;

	// Allocate a socket, and attempt to bind it to the given port.
	g_NetworkSocket = network_AllocateSocket( g_bSocketIsDualStack );
	if ( network_BindSocketToPort( g_NetworkSocket, ulInAddr, g_usLocalPort, false, g_bSocketIsDualStack ) == false )
	{
		bSuccess = true;
		bool bSuccessIP = true;
		usNewPort = g_usLocalPort;
		while ( network_BindSocketToPort( g_NetworkSocket, ulInAddr, ++usNewPort, false, g_bSocketIsDualStack ) == false )
		{
			// Didn't find an available port. Oh well...
			if ( usNewPort == g_usLocalPort )
			{
				// [BB] We couldn't use the specified IP, so just try any.
				if ( ulInAddr != INADDR_ANY )
				{
					ulInAddr = INADDR_ANY;
					bSuccessIP = false;
					continue;
				}
				bSuccess = false;
				break;
			}
		}

		if ( bSuccess == false )
		{
			sprintf( szString, "NETWORK_Construct: Couldn't bind socket to port: %d\n", g_usLocalPort );
			network_Error( szString );
		}
		else if ( bSuccessIP == false )
		{
			sprintf( szString, "NETWORK_Construct: Couldn't bind socket to IP %s, using the default IP instead:\n", pszIPAddress );
			network_Error( szString );
		}
		else
		{
			printf( "NETWORK_Construct: Couldn't bind to %d. Binding to %d instead...\n", g_usLocalPort, usNewPort );
			g_usLocalPort = usNewPort;
		}
	}

	ulArg = true;
	if ( ioctlsocket( g_NetworkSocket, FIONBIO, &ulArg ) == -1 )
		printf( "network_AllocateSocket: ioctl FIONBIO: %s", strerror( errno ));

	// [rc4l] The probe socket. See network.h: verification sent from the socket servers announce to
	// proves only that WE can reach them, because their NAT already has a mapping for us.
	//
	// Port 0 asks the OS for any free port, which is all that matters -- it simply must not be the
	// one they talked to. A failure here is not fatal: probes fall back to the main socket, which is
	// how it behaved before, so the daemon keeps working and only the strictness is lost.
	g_ProbeSocket = network_AllocateSocket( g_bProbeSocketIsDualStack );
	if ( network_BindSocketToPort( g_ProbeSocket, ulInAddr, 0, false, g_bProbeSocketIsDualStack ) == false )
	{
		printf( "NETWORK_Construct: couldn't open a probe socket; reachability checks will be weaker.\n" );
		g_ProbeSocket = g_NetworkSocket;
		g_bProbeSocketIsDualStack = g_bSocketIsDualStack;
	}
	else if ( ioctlsocket( g_ProbeSocket, FIONBIO, &ulArg ) == -1 )
	{
		printf( "NETWORK_Construct: ioctl FIONBIO on probe socket: %s\n", strerror( errno ));
	}

	// Init our read buffer.
	// [BB] Vortex Cortex pointed us to the fact that the smallest huffman code is only 3 bits
	// and it turns into 8 bits when it's decompressed. Thus we need to allocate a buffer that
	// can hold the biggest possible size we may get after decompressing (aka Huffman decoding)
	// the incoming UDP packet.
	g_NetworkMessage.Init( ((MAX_UDP_PACKET * 8) / 3 + 1), BUFFERTYPE_READ );

	// [BB] Get and save our local IP.
	if ( ( ulInAddr == INADDR_ANY ) || ( pszIPAddress == NULL ) )
		LocalAddress = NETWORK_GetLocalAddress( );
	// [BB] We are using a specified IP, so we don't need to figure out what IP we have, but just use the specified one.
	else
	{
		LocalAddress.LoadFromString ( pszIPAddress );
		LocalAddress.usPort = htons ( NETWORK_GetLocalPort() );
	}

	// Print out our local IP address.
	printf( "IP address %s\n", LocalAddress.ToString() );

	printf( "UDP Initialized.\n" );
}

//*****************************************************************************
//
// [rc4l] One socket's worth of receiving. Returns the byte count, or -1 for "nothing to read", which
// covers both an empty non-blocking socket and the errors that are not worth stopping over.
//
// Split out from NETWORK_GetPackets because there are now two sockets to drain, and draining only the
// first one is exactly the bug this exists to prevent.
// [rc4l] sockaddr_storage, because a sockaddr is sixteen bytes and a sockaddr_in6 is twenty-eight.
// A dual-stack socket hands back the larger one, and the kernel refuses with EFAULT rather than
// truncating it, so a v4-sized buffer here does not lose the address: it loses every packet.
static int network_ReceiveFromSocket( SOCKET socket, sockaddr_storage &socketFrom )
{
	int socketFromLength = sizeof( socketFrom );
	int numBytes = 0;

#ifdef WIN32
	numBytes = recvfrom( socket, reinterpret_cast<char *>( g_ucHuffmanBuffer ), sizeof( g_ucHuffmanBuffer ), 0, reinterpret_cast<sockaddr *>( &socketFrom ), &socketFromLength );
#else
	numBytes = recvfrom( socket, reinterpret_cast<char *>( g_ucHuffmanBuffer ), sizeof( g_ucHuffmanBuffer ), 0, reinterpret_cast<sockaddr *>( &socketFrom ), reinterpret_cast<socklen_t *>( &socketFromLength ));
#endif

	// If the number of bytes returned is -1, an error has occured.
	if ( numBytes == -1 )
	{
#ifdef __WIN32__
		errno = WSAGetLastError( );

		// [rc4l] Adapted from zandronum@c461fe1ca6dca804b9849616ffb4a0c1f83aea6b: the oversized packet names its own sender, where theirs names the last packet's.
		if ( errno == WSAEMSGSIZE )
		{
			NETADDRESS_s from;
			from.LoadFromSocketAddress( reinterpret_cast<const sockaddr &>( socketFrom ));
			printf( "NETWORK_GetPackets: WARNING! Oversized packet from %s\n", from.ToString( ));
		}
		// [AK] Don't print an error message when the connection is blocked or reset.
		else if (( errno != WSAEWOULDBLOCK ) && ( errno != WSAECONNRESET ))
			printf( "NETWORK_GetPackets: WARNING!: Error #%d: %s\n", errno, strerror( errno ));
#else
		// [AK] Don't print an error message when the connection is blocked or refused.
		if (( errno != EWOULDBLOCK ) && ( errno != ECONNREFUSED ))
			printf( "NETWORK_GetPackets: WARNING!: Error #%d: %s\n", errno, strerror( errno ));
#endif
	}

	return numBytes;
}

//*****************************************************************************
//
// [rc4l] features/net-webrtc: a STUN Binding request answered on the socket it came in on with the address it came from, which is how browsers and servers learn their public address; false for anything else.
static bool network_AnswerStun( SOCKET socket, const sockaddr_storage &socketFrom, int numBytes )
{
	if ( !zx::webrtc::ComputeIsStunBindingRequest( g_ucHuffmanBuffer, static_cast<size_t>( numBytes )))
		return false;
	unsigned char ip[16];
	size_t ipLength = 0;
	unsigned short port = 0;
	int fromLength = 0;
	if ( socketFrom.ss_family == AF_INET )
	{
		const sockaddr_in &from = reinterpret_cast<const sockaddr_in &>( socketFrom );
		memcpy( ip, &from.sin_addr, 4 );
		ipLength = 4;
		port = ntohs( from.sin_port );
		fromLength = sizeof( sockaddr_in );
	}
	else
	{
		const sockaddr_in6 &from = reinterpret_cast<const sockaddr_in6 &>( socketFrom );
		const unsigned char *sixteen = reinterpret_cast<const unsigned char *>( &from.sin6_addr );
		if ( zx::IsV4MappedV6( sixteen ))
		{
			zx::ExtractMappedV4( sixteen, ip );
			ipLength = 4;
		}
		else
		{
			memcpy( ip, sixteen, 16 );
			ipLength = 16;
		}
		port = ntohs( from.sin6_port );
		fromLength = sizeof( sockaddr_in6 );
	}
	unsigned char response[zx::webrtc::kStunMaxResponse];
	const size_t length = zx::webrtc::ComputeStunBindingResponse( g_ucHuffmanBuffer, static_cast<size_t>( numBytes ), ip, ipLength, port, response, sizeof( response ));
	if ( length > 0 )
		sendto( socket, reinterpret_cast<const char *>( response ), static_cast<int>( length ), 0, reinterpret_cast<const sockaddr *>( &socketFrom ), fromLength );
	return true;
}

//*****************************************************************************
//
int NETWORK_GetPackets( void )
{
	// [rc4l] Ported from zandronum@450ec7604b4e3cd1367b4bdf318a9e950243e57f: the decode is bounded by the message it writes into.
	int numDecodedBytes = g_NetworkMessage.ulMaxSize;
	sockaddr_storage socketFrom;
	int numBytes = 0;

	for ( ;; )
	{
		SOCKET socket = g_NetworkSocket;
		numBytes = network_ReceiveFromSocket( g_NetworkSocket, socketFrom );

		// [rc4l] The probe socket is NOT write-only, and treating it as though it were took the whole
		// registry down: verification requests leave by it, servers reply to whatever address the request
		// arrived from, and so every verification reply lands here and nowhere else. Draining only the
		// main socket meant no server could ever verify, and therefore none could ever be listed.
		if (( numBytes <= 0 ) && ( g_ProbeSocket != g_NetworkSocket ))
		{
			socket = g_ProbeSocket;
			numBytes = network_ReceiveFromSocket( g_ProbeSocket, socketFrom );
		}

		// No packets or an error, so don't process anything.
		if ( numBytes <= 0 )
			return 0;

		if ( !network_AnswerStun( socket, socketFrom, numBytes ))
			break;
	}
	g_lRawLength = numBytes;

	// If the number of bytes we're receiving exceeds our buffer size, ignore the packet.
	if ( numBytes >= static_cast<int>( g_NetworkMessage.ulMaxSize ))
		return 0;

	// Decode the huffman-encoded message we received.
	HUFFMAN_Decode( g_ucHuffmanBuffer, static_cast<unsigned char *>( g_NetworkMessage.pbData ), numBytes, &numDecodedBytes );
	g_NetworkMessage.ulCurrentSize = numDecodedBytes;
	g_NetworkMessage.ByteStream.pbStream = g_NetworkMessage.pbData;
	g_NetworkMessage.ByteStream.pbStreamEnd = g_NetworkMessage.ByteStream.pbStream + g_NetworkMessage.ulCurrentSize;

	// Store the IP address of the sender.
	g_AddressFrom.LoadFromSocketAddress( reinterpret_cast<const sockaddr &>( socketFrom ));

	return g_NetworkMessage.ulCurrentSize;
}

//*****************************************************************************
//
NETADDRESS_s NETWORK_GetFromAddress( void )
{
	return ( g_AddressFrom );
}

//*****************************************************************************
//
// [rc4l] The last datagram as it arrived, before decoding, valid until the next send overwrites the buffer.
const unsigned char *NETWORK_GetRawPacket( int &length )
{
	length = g_lRawLength;
	return g_ucHuffmanBuffer;
}

//*****************************************************************************
//
// [rc4l] A datagram that came over a browser's WebSocket, decoded into the message buffer as though it arrived from address.
int NETWORK_InjectPacket( const unsigned char *bytes, int length, const NETADDRESS_s &address )
{
	if (( length <= 0 ) || ( length >= static_cast<int>( g_NetworkMessage.ulMaxSize )) || ( length > static_cast<int>( sizeof( g_ucHuffmanBuffer ))))
		return 0;
	memcpy( g_ucHuffmanBuffer, bytes, length );
	int numDecodedBytes = g_NetworkMessage.ulMaxSize;
	HUFFMAN_Decode( g_ucHuffmanBuffer, static_cast<unsigned char *>( g_NetworkMessage.pbData ), length, &numDecodedBytes );
	g_NetworkMessage.ulCurrentSize = numDecodedBytes;
	g_NetworkMessage.ByteStream.pbStream = g_NetworkMessage.pbData;
	g_NetworkMessage.ByteStream.pbStreamEnd = g_NetworkMessage.ByteStream.pbStream + g_NetworkMessage.ulCurrentSize;
	g_AddressFrom = address;
	return g_NetworkMessage.ulCurrentSize;
}

//*****************************************************************************
//
// [rc4l] The first long of an encoded datagram, the command it starts with, or -1 when it decodes to less.
long NETWORK_DecodeFirstLong( const unsigned char *bytes, int length )
{
	unsigned char decoded[16];
	int numDecodedBytes = sizeof( decoded );
	if ( length <= 0 )
		return -1;
	HUFFMAN_Decode( bytes, decoded, length, &numDecodedBytes );
	if ( numDecodedBytes < 4 )
		return -1;
	return static_cast<long>( static_cast<int>( decoded[0] | ( decoded[1] << 8 ) | ( decoded[2] << 16 ) | ( static_cast<unsigned>( decoded[3] ) << 24 )));
}

//*****************************************************************************
//
// [rc4l] Encoded bytes sent as they are from the main socket, a browser's launcher query passed on to a server.
void NETWORK_SendRaw( const unsigned char *bytes, int length, const NETADDRESS_s &address )
{
	struct sockaddr_storage socketAddress;
	const int addressLength = address.ToSocketAddress( socketAddress, g_bSocketIsDualStack );
	sendto( g_NetworkSocket, reinterpret_cast<const char *>( bytes ), length, 0, reinterpret_cast<sockaddr *>( &socketAddress ), addressLength );
}

//*****************************************************************************
//
// [rc4l] The higher of the two descriptors, for select's nfds argument. On Windows nfds is ignored,
// but it is computed there too rather than left as a platform-shaped difference to trip over later.
SOCKET NETWORK_MaxSocket( void )
{
	return (( g_ProbeSocket > g_NetworkSocket ) ? g_ProbeSocket : g_NetworkSocket );
}

//*****************************************************************************
//
// [rc4l] The buffer encoded and sent from socket, returning what sendto did, or 0 with nothing to send.
static int network_SendFromSocket( SOCKET socket, bool socketIsDualStack, NETBUFFER_s *buffer, const NETADDRESS_s &address )
{
	int numBytesOut = sizeof( g_ucHuffmanBuffer );

	buffer->ulCurrentSize = buffer->CalcSize( );

	// Nothing to do.
	if ( buffer->ulCurrentSize == 0 )
		return 0;

	// Convert the IP address to a socket address.
	// [rc4l] sockaddr_storage, big enough for a v6 address. sockaddr_in is 16 bytes and a v6
	// socket address is 28, so the old local could not hold what ToSocketAddress now writes.
	struct sockaddr_storage socketAddress;
	const int addressLength = address.ToSocketAddress( socketAddress, socketIsDualStack );

	HUFFMAN_Encode( static_cast<unsigned char *>( buffer->pbData ), g_ucHuffmanBuffer, buffer->ulCurrentSize, &numBytesOut );
	return sendto( socket, reinterpret_cast<const char *>( g_ucHuffmanBuffer ), numBytesOut, 0, reinterpret_cast<sockaddr *>( &socketAddress ), addressLength );
}

//*****************************************************************************
//
// [rc4l] NETWORK_LaunchPacket from its own socket (network.h), since a different source port has no NAT mapping to ride in on.
void NETWORK_LaunchProbePacket( NETBUFFER_s *buffer, NETADDRESS_s address )
{
	network_SendFromSocket( g_ProbeSocket, g_bProbeSocketIsDualStack, buffer, address );
}

//*****************************************************************************
//
void NETWORK_LaunchPacket( NETBUFFER_s *buffer, NETADDRESS_s address )
{
	// [rc4l] features/net-webrtc: a browser's stand-in address is reached over its WebSocket.
	uint32_t connection = 0;
	if ( RELAY_IsBrowser( address, connection ))
	{
		int numBytesOut = sizeof( g_ucHuffmanBuffer );
		buffer->ulCurrentSize = buffer->CalcSize( );
		if ( buffer->ulCurrentSize == 0 )
			return;
		HUFFMAN_Encode( static_cast<unsigned char *>( buffer->pbData ), g_ucHuffmanBuffer, buffer->ulCurrentSize, &numBytesOut );
		RELAY_SendToBrowser( connection, g_ucHuffmanBuffer, numBytesOut );
		return;
	}

	// If sendto returns -1, there was an error.
	// [rc4l] Ported from zandronum@c461fe1ca6dca804b9849616ffb4a0c1f83aea6b: the error handling's layout and names, on our shared send.
	if ( network_SendFromSocket( g_NetworkSocket, g_bSocketIsDualStack, buffer, address ) == -1 )
	{
#ifdef __WIN32__
		int error = WSAGetLastError( );

		// Wouldblock is silent.
		if ( error != WSAEWOULDBLOCK )
		{
			switch ( error )
			{
				case WSAEACCES:
					printf( "NETWORK_LaunchPacket: Error #%d, WSAEACCES: Permission denied for address: %s\n", error, address.ToString( ));
					return;

				case WSAEADDRNOTAVAIL:
					printf( "NETWORK_LaunchPacket: Error #%d, WSAEADDRENOTAVAIL: Address %s not available\n", error, address.ToString( ));
					return;

				case WSAEHOSTUNREACH:
					printf( "NETWORK_LaunchPacket: Error #%d, WSAEHOSTUNREACH: Address %s unreachable\n", error, address.ToString( ));
					return;

				default:
					printf( "NETWORK_LaunchPacket: Error #%d\n", error );
					return;
			}
		}
#else
		// [AK] Don't print an error message when the connection is blocked or refused.
		if (( errno != EWOULDBLOCK ) && ( errno != ECONNREFUSED ))
		{
			printf( "NETWORK_LaunchPacket: %s\n", strerror( errno ));
			printf( "NETWORK_LaunchPacket: Address %s\n", address.ToString( ));
		}
#endif
	}
}

//*****************************************************************************
//
NETADDRESS_s NETWORK_GetLocalAddress( void )
{
	char				szBuffer[512];
	// [rc4l] sockaddr_storage, for the reason in NETWORK_GetPackets: a dual-stack socket names
	// itself with a sockaddr_in6, and the smaller struct makes getsockname fail rather than
	// truncate. Only the port is wanted here, and LoadFromSocketAddress knows how to find it in
	// either family instead of trusting the two layouts to agree.
	struct sockaddr_storage	SocketAddress;
	int					iNameLength;

#ifndef __WINE__
	gethostname( szBuffer, 512 );
#endif
	szBuffer[512-1] = 0;

	// Convert the host name to our local 
	NETADDRESS_s Address ( szBuffer );

	iNameLength = sizeof( SocketAddress );
#ifndef	WIN32
	if ( getsockname ( g_NetworkSocket, (struct sockaddr *)&SocketAddress, (socklen_t *)&iNameLength) == -1 )
#else
	if ( getsockname ( g_NetworkSocket, (struct sockaddr *)&SocketAddress, &iNameLength ) == -1 )
#endif
	{
		printf( "NETWORK_GetLocalAddress: Error getting socket name: %s", strerror( errno ));
	}

	NETADDRESS_s Named;
	Named.LoadFromSocketAddress( reinterpret_cast<const sockaddr &>( SocketAddress ));
	Address.usPort = Named.usPort;
	return ( Address );
}

//*****************************************************************************
//
NETBUFFER_s *NETWORK_GetNetworkMessageBuffer( void )
{
	return ( &g_NetworkMessage );
}

//*****************************************************************************
//
ULONG NETWORK_ntohs( ULONG ul )
{
	return ( ntohs( (u_short)ul ));
}

//*****************************************************************************
//
USHORT NETWORK_GetLocalPort( void )
{
	return ( g_usLocalPort );
}

//*****************************************************************************
//*****************************************************************************
//
void network_Error( const char *pszError )
{
	printf( "\\cd%s\n", pszError );
}

//*****************************************************************************
//
// [rc4l] Whether our sockets speak both families. The bind below has to hand a socket the matching
// kind of address, and only this knows which kind it got.


//*****************************************************************************
//
// [rc4l] A socket that hears v6 AND v4, matching what the engine does.
//
// The registry has to be reachable by every server and every launcher, so it is the last thing that
// should be picky about families. Turning IPV6_V6ONLY off makes one v6 socket accept v4 peers too,
// arriving as ::ffff:a.b.c.d, which NETADDRESS_s::LoadFromSocketAddress puts straight back into v4 so
// nothing downstream sees the mapped form. The ban list, the server set and the reach cookies all
// key on addresses, and every one of them would break if the same host were two different addresses
// depending on which way it came in.
//
// Falls back to a plain v4 socket for the same reasons it does in the engine: the option defaults
// differently across platforms, the stack can be disabled outright, and a registry that only hears
// v6 would be invisible to every server that exists today.
// [rc4l] Reports what it got instead of writing a global, so two sockets cannot overwrite each
// other's answer.
static SOCKET network_AllocateSocket( bool &bGotDualStack )
{
	SOCKET	Socket;

	Socket = socket( PF_INET6, SOCK_DGRAM, IPPROTO_UDP );
	if ( Socket != INVALID_SOCKET )
	{
		int off = 0;
		if ( setsockopt( Socket, IPPROTO_IPV6, IPV6_V6ONLY, (const char *)&off, sizeof( off )) == 0 )
		{
			bGotDualStack = true;
			return ( Socket );
		}

		closesocket( Socket );
	}

	bGotDualStack = false;

	// Allocate a socket.
	Socket = socket( PF_INET, SOCK_DGRAM, IPPROTO_UDP );
	if ( Socket == INVALID_SOCKET )
		network_Error( "network_AllocateSocket: Couldn't create socket!" );

	return ( Socket );
}

//*****************************************************************************
//
bool network_BindSocketToPort( SOCKET Socket, ULONG ulInAddr, USHORT usPort, bool bReUse, bool bDualStack )
{
	int		iErrorCode;

	// setsockopt needs an int, bool won't work
	int		enable = 1;

	// Allow the network socket to broadcast. Meaningless on a v6 socket, which has multicast and no
	// broadcast at all, and harmless: the call simply fails there.
	setsockopt( Socket, SOL_SOCKET, SO_BROADCAST, (const char *)&enable, sizeof( enable ));
	if ( bReUse )
		setsockopt( Socket, SOL_SOCKET, SO_REUSEADDR, (const char *)&enable, sizeof( enable ));

	// [rc4l] Bind to match the SOCKET'S family. in6addr_any covers every v4 address as well on a
	// dual-stack socket; handing it a sockaddr_in fails outright and the registry never comes up.
	if ( bDualStack )
	{
		struct sockaddr_in6 address6;
		memset( &address6, 0, sizeof( address6 ));
		address6.sin6_family = AF_INET6;
		address6.sin6_addr = in6addr_any;
		address6.sin6_port = htons( usPort );

		iErrorCode = bind( Socket, (sockaddr *)&address6, sizeof( address6 ));
		return ( iErrorCode != SOCKET_ERROR );
	}

	struct sockaddr_in address;
	memset (&address, 0, sizeof(address));
	address.sin_family = AF_INET;
	address.sin_addr.s_addr = ulInAddr;
	address.sin_port = htons( usPort );

	iErrorCode = bind( Socket, (sockaddr *)&address, sizeof( address ));
	if ( iErrorCode == SOCKET_ERROR )
		return ( false );

	return ( true );
}


#ifndef	WIN32
extern int	stdin_ready;
extern int	do_stdin;
#endif

// [BB] We only need this for the server console input under Linux.
void I_DoSelect (void)
{
#ifdef		WIN32
	// [BC] We need this code here to be executed. The point of this function is to
	// make the thread sleep until a packet is received. That way, the thread doesn't
	// use 100% of the CPU.
    struct timeval   timeout;
    fd_set           fdset;

    FD_ZERO(&fdset);
    FD_SET(g_NetworkSocket, &fdset);
    // [rc4l] Verification replies arrive on the probe socket, so it has to be waited on too. The
    // one second timeout below would have polled it eventually, but "eventually" against a four
    // second verification window is not a margin worth keeping.
    FD_SET(g_ProbeSocket, &fdset);
    timeout.tv_sec = 1;
    timeout.tv_usec = 0;
    if (select (static_cast<int>(NETWORK_MaxSocket())+1, &fdset, NULL, NULL, &timeout) == -1)
        return;
#else
    struct timeval   timeout;
    fd_set           fdset;

    FD_ZERO(&fdset);
    if (do_stdin)
    	FD_SET(0, &fdset);

    FD_SET(g_NetworkSocket, &fdset);
    // [rc4l] Same reason as the Windows branch above: replies to a verification request come back on
    // the probe socket, so it belongs in the wait set.
    FD_SET(g_ProbeSocket, &fdset);
    timeout.tv_sec = 1;
    timeout.tv_usec = 0;
    if (select (static_cast<int>(NETWORK_MaxSocket())+1, &fdset, NULL, NULL, &timeout) == -1)
        return;

    stdin_ready = FD_ISSET(0, &fdset);
#endif
} 
