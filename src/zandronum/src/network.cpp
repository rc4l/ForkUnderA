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

#include "networkheaders.h"

// [BB] Special things necessary for NETWORK_GetLocalAddress() under Linux.
#ifdef __unix__
#include <net/if.h>
#define inaddrr(x) (*(struct in_addr *) &ifr->x[sizeof sa.sin_port])
#define IFRSIZE   ((int)(size * sizeof (struct ifreq)))
#ifdef __FreeBSD__
#include <machine/param.h>
#endif
#endif

// [rc4l] getifaddrs() is the portable way to enumerate interface addresses -- present on macOS, BSD
// and Linux alike, unlike the SIOCGIFCONF dance above which was gated on __unix__ (undefined by Apple)
// and so never ran on macOS. Used by NETWORK_GetLocalAddress to find the real LAN IP.
#ifndef _WIN32
#include <ifaddrs.h>
#include <net/if.h>
#endif

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#include <ctype.h>
#include <math.h>
#include <set>
#include <vector>
#include <string>
#include "../GeoIP/GeoIP.h"
#include "w_wad.h" // [rc4l] the shipped country table is a lump in zandronum.pk3
#include "features/server-browser/computation/geoiptable_compute.h"
#include "features/net/computation/v6mapped_compute.h"
#include "features/federated-server-registry/computation/lanbroadcast_compute.h"   // [Doruk-Aksoy] where the LAN socket listens

// [Doruk-Aksoy] Windows hands a broadcast to a socket bound to one address; Linux and macOS only to one bound to every address.
#ifdef _WIN32
#define NETWORK_HEARS_BROADCASTS_ON_BOUND_ADDRESS true
#else
#define NETWORK_HEARS_BROADCASTS_ON_BOUND_ADDRESS false
#endif

#include "c_console.h"
#include "c_dispatch.h"
#include "cl_demo.h"
#include "cl_main.h"
#include "cl_statistics.h"   // [KI] the client's nettraffic counters, fed from the transport since zandronum@173f74aa07b893e0c6451f6947ae20f45eb733c2
#include "doomtype.h"
#include "huffman.h"
#include <zstd.h>   // [KI] deps/zstd, the vendored single-file library
#include "i_system.h"
#include "sv_main.h"
#include "m_random.h"
#include "network.h"
#include "features/net/zx_offline.h"   // [rc4l] OfflineLaunch
#include "sbar.h"
#include "v_video.h"
#include "version.h"
#include "g_level.h"
#include "p_lnspec.h"
#include "cmdlib.h"
#include "templates.h"
#include "p_acs.h"
#include "d_netinf.h"

#include "md5.h"
#include "doomerrors.h"
#include "features/telemetry/telemetry.h"
#include "features/net-transport/netconditions.h"   // [rc4l] fua_net_fakeping, fua_net_fakeloss
#include "features/handoff/seam.h"   // [rc4l] ZX_SEAM, where the netcode runs
#include "features/net-transport/recvthread.h"   // [rc4l] a server's receive thread
#include "features/net-transport/computation/zstdwire_compute.h"   // [KI] the pure zstd wire decisions
#include "features/dev-mode/devmode.h"   // [rc4l] a change of role opens or closes the dev-mode gate
#include "features/stock-extras/computation/stockextras_compute.h"   // [Doruk-Aksoy] stock extras hash apart in the join checksum
#include "features/mapinfo-auth/computation/mapinfoauth_compute.h"   // [Doruk-Aksoy] ComputeUMapInfoCompared
#include <cstddef>
#include <climits>   // [Doruk-Aksoy] LLONG_MAX, every deferred datagram due
#include <future>
#include <mutex>
#include <string>
#include <vector>
#include "computation/inbackground_compute.h"   // [Doruk-Aksoy] the loaded files hashed on threads of their own
#include "features/wad-download/zx_filehash.h"   // [Doruk-Aksoy] Md5OfFile, safe off the main thread
#include "features/mainloop/mainloop.h"   // [Doruk-Aksoy] Stepped, a main thread that may not wait
#include "features/net-webrtc/zx_webrtc.h"   // [rc4l] browser players' datagrams, and a browser build's every one

enum LumpAuthenticationMode {
	LAST_LUMP,
	ALL_LUMPS
};

// [AK] A structure for initializing lumps that are going to be authenticated.
struct AUTHENTICATELUMP_s
{
	std::string Name;
	LumpAuthenticationMode Mode;
	namespace_t NameSpace;

	// [AK] Determines what namespace is designated to this lump and returns a string of the namespace. By default,
	// the namespace is global, in case an invalid namespace is provided.
	FString GetNameSpace( FScanner &sc )
	{
		NameSpace = ns_global;
		sc.MustGetString( );

		if ( stricmp( sc.String, "sprite" ) == 0 )
			NameSpace = ns_sprites;
		else if ( stricmp( sc.String, "flat" ) == 0 )
			NameSpace = ns_flats;
		else if ( stricmp( sc.String, "texture" ) == 0 )
			NameSpace = ns_newtextures;
		else if ( stricmp( sc.String, "hires" ) == 0 )
			NameSpace = ns_hires;
		else if ( stricmp( sc.String, "voxel" ) == 0 )
			NameSpace = ns_voxels;
		else if ( stricmp( sc.String, "sound" ) == 0 )
			NameSpace = ns_sounds;
		else if ( stricmp( sc.String, "patch" ) == 0 )
			NameSpace = ns_patches;
		else if ( stricmp( sc.String, "graphics" ) == 0 )
			NameSpace = ns_graphics;
		else if ( stricmp( sc.String, "music" ) == 0 )
			NameSpace = ns_music;
		else if ( stricmp( sc.String, "global" ) != 0 )
			sc.ScriptMessage( "Invalid namespace \"%s\" was declared, switching to global instead.", sc.String );

		return ( NameSpace != ns_global ? sc.String : "global" );
	}

	// [AK] Comparison function, necessary for std::set. We're only concerned about a lump's name
	// and namespace. The authentication mode (LAST_LUMP or ALL_LUMPS) isn't really important to check.
	bool operator< ( const AUTHENTICATELUMP_s &Other ) const
	{
		if ( Name == Other.Name )
			return ( NameSpace < Other.NameSpace );

		return ( Name < Other.Name );
	}
};

// [BB] Implement the string table and the conversion functions for the SVC and SVC2 enums.
#include "network_enums.h"
#define GENERATE_ENUM_STRINGS  // Start string generation
#include "network_enums.h"
#undef GENERATE_ENUM_STRINGS   // Stop string generation

void SERVERCONSOLE_UpdateIP( NETADDRESS_s LocalAddress );

//*****************************************************************************
//	VARIABLES

static	TArray<NetworkPWAD>	g_PWADs;
static	TArray<NetworkPWAD>	g_AuthenticatedWADs; // [SB] All authenticated WAD files, including IWAD and engine PK3
// [Doruk-Aksoy] The listed files' hashes still being worked out, with each one's wad number and path, guarded by the lock.
static	std::vector<std::future<std::string>>	g_PWADHashes;
static	std::vector<int>	g_PWADHashWads;
static	std::vector<std::string>	g_PWADHashPaths;
static	std::mutex	g_PWADHashesLock;
static	FString		g_IWAD; // [RC/BB] Which IWAD are we using?

// [rc4l] And how big it is, for SQF2_FUA_WAD_SIZES. Measured where the PWAD sizes are, and for the
// same reason: once per wad set rather than once per launcher query.
static	unsigned int	g_IWADSize = 0;

FString g_lumpsAuthenticationChecksum;
FString g_lumpsAuthenticationMainChecksum;
FString g_MapCollectionChecksum;

// [Doruk-Aksoy] features/stock-extras -- the checksums a joining client may send: the main lumps with any subset of the stock extras this side loaded.
static TArray<FString> g_lumpsAuthenticationAccepted;

static TArray<LONG> g_LumpNumsToAuthenticate ( 0 );

// The current network state. Single player, client, server, etc.
static	LONG			g_lNetworkState = NETSTATE_SINGLE;

// Buffer that holds the data from the most recently received packet.
static	NETBUFFER_s		g_NetworkMessage;

// Network address that the most recently received packet came from.
static	NETADDRESS_s	g_AddressFrom;

// Our network socket.
static	SOCKET			g_NetworkSocket;

// Socket for listening for LAN games.
static	SOCKET			g_LANSocket;

// [rc4l] Send-only v4 socket for broadcasting THIS server onto the LAN. Exists only because the game
// socket is dual-stack IPv6 and a v6 socket cannot send a v4 broadcast; see NETWORK_LaunchBroadcast.
static	SOCKET			g_LANBroadcastSocket = INVALID_SOCKET;
// [BB] Did binding the LAN socket fail?
static	bool				g_bLANSocketInvalid = false;

// Our local port.
static	USHORT			g_usLocalPort;
// [rc4l] The address the game socket bound, which -useip names, so the server's other listeners bind it too.
static	ULONG			g_ulBoundInAddr = INADDR_ANY;
// [rc4l] When the datagram NETWORK_GetPackets last returned arrived, on I_MSTime's clock.
static	unsigned		g_ulArrivalMS = 0;
// [Doruk-Aksoy] A client's datagrams set aside with a tic in flight on the game thread, each stamped as it arrived, read first by the next NETWORK_GetPackets.
static	zx::nettransport::HeldPackets	g_DeferredInbound;
// [Doruk-Aksoy] At most this many set aside, as many as a server's receive thread queues.
static	const size_t	DEFERRED_INBOUND_CAPACITY = 4096;

// Buffer for the Huffman encoding.
static	UCHAR			g_ucHuffmanBuffer[131072];

// Our local address;
NETADDRESS_s	g_LocalAddress;

// [BB]
static	TArray<const PClass*> g_ActorNetworkIndexClassPointerMap;

// [BB]
static GeoIP * g_GeoIPDB = NULL;

// [BB]
extern int restart;

// [AK] Did we need to authenticate a lump that has a duplicate?
static bool g_bDuplicateLumpAuthenticated = false;

// [rc4l] Whether our sockets ended up speaking both families. Two things need it: the bind has to
// hand a socket the matching kind of address, and every SEND to a v4 peer has to be dressed as
// ::ffff:a.b.c.d, because an AF_INET6 socket refuses a sockaddr_in outright.
static bool g_bSocketIsDualStack = false;

// [TP] Named ACS scripts share the name pool with all other names in the engine, which means named script numbers may
// differ wildly between systems, e.g. if the server and client have different vid_renderer values the names will
// already be off. So we create a special index of script names here.
static TArray<FName> g_ACSNameIndex;

// [SB] Zstandard (de)compression contexts
// [KI] Ported from zandronum@899256bbdabd2b9bd3e69f7c72cfeb9f39faed5a and zandronum@65c18dca9d3cd2a2f9624dc90daa56991ecac303: the contexts and the zstddict dictionary both ends must share.
static ZSTD_CCtx *g_zstdCctx = nullptr;
static ZSTD_DCtx *g_zstdDctx = nullptr;
static unsigned g_zstdDictId = 0;
static ZSTD_CDict *g_zstdCdict = nullptr;
static ZSTD_DDict *g_zstdDdict = nullptr;

// [Kaori-Chani] features/net-snapshot: what the last launch cost on the wire, which only the
// launch knows, read back by NETWORK_GetLastLaunchWireSize.
static unsigned	g_lastLaunchWireSize = 0;
static unsigned	g_receivedWireSize = 0;
static bool		g_lastLaunchUsedZstd = false;

// [SB] Hashes for Freedoom lumps that must be detected for Doom network compatibility.
static const std::vector<std::string> g_FreedoomPlayPalHashes = {
	"2e01ae6258f2a0fdad32125537efe1af", // Freedoom PLAYPAL hash
	"4804c7f34b5285c334a7913dd98fae16", // Freedoom 0.8-beta1 PLAYPAL hash
	"2e01ae6258f2a0fdad32125537efe1af", // Freedoom 0.11.3 PLAYPAL hash
	"7fe3ed884aff7774526ed9b61018f6fe", // Freedoom 0.12.0 PLAYPAL hash
	"c7ac0dbbebc979a2c948a4c9afd6b4af", // Freedoom 0.13.0 PLAYPAL hash
};

static const std::vector<std::string> g_FreedoomColormapHashes = {
	"bb535e66cae508e3833a5d2de974267b", // Freedoom COLORMAP hash
	"100c2c81afe87bb6dd1dbcadee9a7e58", // Freedoom 0.8-beta1 COLORMAP hash
	"4c7d4028a88f7929d9c553f65bb265ba", // Freedoom 0.9 COLORMAP hash
	"90d4527e1836e373f1cc6f2c9d5e3ba3", // Freedoom 0.12.0 COLORMAP hash
};

static const std::vector<std::string> g_FreedoomDehackedHashes = {
	"3c48ccc87e71d791ee3df64668b3fb42", // Freedoom 0.8-beta1
	"9de9ddd0bc435cb8572db76a13d3140f", // Freedoom 0.8
	"90e9007b1efc1e35eeacc99c5971a15b", // Freedoom 0.9
	"67b253fe502cbf269e2cd2f6b7e76f17", // Freedoom 0.10
	"61f49a1c915c7ccaea016b51441bef1d", // Freedoom 0.11.3
	"4004b707e3bbf28fe58a6d8282784fbc", // Freedoom Phase 1 0.12.0
	"a87016a0610d8023e6fdae013c8c001c", // Freedoom Phase 2 0.12.0
	"015a23f11718e5bc2fab7f3d6f946743", // Freedoom Phase 1 0.13.0
	"0fe45773c7b9eefd1ca07f1f89d34b76", // Freedoom Phase 2 0.13.0
};

//*****************************************************************************
//	PROTOTYPES

static	void			network_InitZstd( void );
static	void			network_DestructZstd( void );
static	ULONG			network_DecodeDatagram( LONG lNumBytes );
static	int				network_TakeDatagram( LONG lNumBytes, const sockaddr_storage &SocketFrom );
static	void			network_CountLaunched( const NETBUFFER_s *buffer, const NETADDRESS_s &address, int numBytes, bool bUsedZstd );
static	void			network_InitPWADList( void );
static	void			network_TakePWADHashes( void );
static	void			network_Error( const char *pszError );
static	SOCKET			network_AllocateSocket( bool bWantDualStack, bool &bGotDualStack );
static	bool			network_BindSocketToPort( SOCKET Socket, ULONG ulInAddr, USHORT usPort, bool bReUse, bool bDualStack );

// [rc4l] Whether packets can go anywhere: through the socket, or a browser build's WebRTC.
static bool network_HasTransport( void )
{
	return ( g_NetworkSocket != INVALID_SOCKET ) || zx::webrtc::CarriesEverything( );
}
static	bool			network_GenerateLumpMD5HashAndWarnIfNeeded( const int LumpNum, const char *LumpName, FString &MD5Hash );
static	bool			network_HashStockExtraLump( const int LumpNum, std::vector<std::string> &ExtraChecksums );
static	void			network_CheckIfDuplicateLump( const int LumpNum ); // [AK]
static	void			network_AddSpritesToList( std::set<AUTHENTICATELUMP_s> &list, const char *name, const std::set<char> frames, const LumpAuthenticationMode mode ); // [AK]
static	void			network_ParseLumpAuthenticationMode( FScanner &sc, LumpAuthenticationMode &mode );

//*****************************************************************************
//	CONSOLE VARIABLES

// [KI] Ported from zandronum@e877ce1dd86b0b65c4c3b1ea52ecb4e6b3eadc1c: the zstd level, threshold and smart-fallback cvars, the clamp through the tested helper.
// [Doruk-Aksoy] Default 1, not 3.3's 12: with four clients level 12 took ~9% of a server's tic for 7% fewer bytes (features/config-migrate resets saved 12s).
CUSTOM_CVAR( Int, net_zstd_level, 1, CVAR_ARCHIVE|CVAR_NOSETBYACS )
{
	// [SB] Clamp the value to the valid range of compression levels.
	const int clamped = zx::nettransport::ComputeZstdLevelClamped( self, ZSTD_maxCLevel( ));
	if ( clamped != self )
	{
		self = clamped;
		return;
	}

	// [SB] The compression level is part of the CDict object, so we need to re-init Zstandard.
	if ( gamestate != GS_STARTUP )
	{
		network_DestructZstd();
		network_InitZstd();
	}
}

CVAR( Int, net_zstd_threshold, 100, CVAR_ARCHIVE|CVAR_NOSETBYACS )
CVAR( Bool, net_zstd_smart, false, CVAR_ARCHIVE|CVAR_NOSETBYACS )

//*****************************************************************************
//	FUNCTIONS

// [rc4l] The game socket bound to usPort (or the next free one), the LAN listener when asked for, and our local address.
static void network_OpenSockets( USHORT usPort, bool bAllocateLANSocket )
{
	char			szString[128];
	ULONG			ulArg;
	USHORT			usNewPort;
	bool			bSuccess;

	ULONG ulInAddr = INADDR_ANY;
	const char* pszIPAddress = Args->CheckValue( "-useip" );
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
	// [rc4l] v4 alone when -useip names an address, since a dual-stack socket binds every one and -useip went unheard: the harness's loopback instances asked Windows Firewall for access.
	g_NetworkSocket = network_AllocateSocket( ulInAddr == INADDR_ANY, g_bSocketIsDualStack );
	// [BB] If we can't allocate a socket, sending / receiving net packets won't work.
	if ( g_NetworkSocket == INVALID_SOCKET )
		network_Error( "NETWORK_Construct: Couldn't allocate socket. You will not be able to host or join servers.\n" );
	else if ( network_BindSocketToPort( g_NetworkSocket, ulInAddr, g_usLocalPort, false, g_bSocketIsDualStack ) == false )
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
			Printf( "NETWORK_Construct: Couldn't bind to %d. Binding to %d instead...\n", g_usLocalPort, usNewPort );
			g_usLocalPort = usNewPort;
		}
	}

	g_ulBoundInAddr = ulInAddr;

	ulArg = true;
	if ( ioctlsocket( g_NetworkSocket, FIONBIO, &ulArg ) == -1 )
		printf( "network_AllocateSocket: ioctl FIONBIO: %s", strerror( errno ));

	// If we're not starting a server, setup a socket to listen for LAN servers.
	if ( bAllocateLANSocket )
	{
		// [rc4l] v4 ON PURPOSE. LAN discovery is a broadcast to 255.255.255.255, and IPv6 has no
		// broadcast at all -- it has multicast instead, which is a different protocol and a
		// different address. A dual-stack socket here simply never sees a LAN server.
		bool bLANDualStack = false;
		g_LANSocket = network_AllocateSocket( false, bLANDualStack );
		if ( network_BindSocketToPort( g_LANSocket, zx::ComputeLanListenInAddr( ulInAddr, NETWORK_HEARS_BROADCASTS_ON_BOUND_ADDRESS ), DEFAULT_BROADCAST_PORT, true, bLANDualStack ) == false )
		{
			sprintf( szString, "network_BindSocketToPort: Couldn't bind LAN socket to port: %d. You will not be able to see LAN servers in the browser.", DEFAULT_BROADCAST_PORT );
			network_Error( szString );
			// [BB] The socket won't work in this case, make sure not to use it.
			g_bLANSocketInvalid = true;
		}

		if ( ioctlsocket( g_LANSocket, FIONBIO, &ulArg ) == -1 )
			printf( "network_AllocateSocket: ioctl FIONBIO: %s", strerror( errno ));
	}

	// [rc4l] If we ARE a server and the game socket went dual-stack, open a dedicated v4 socket
	// solely to broadcast this server onto the LAN. A dual-stack v6 socket cannot send a v4
	// broadcast at all, which is why LAN discovery of a hosted server silently stopped working.
	//
	// Bound to an EPHEMERAL port on purpose. A second socket sharing the game port would, on
	// BSD/macOS, steal inbound v4 game datagrams away from the dual-stack socket and break v4
	// joiners -- a worse regression than the one being fixed. Since the source port is therefore
	// not the game port, the real game port rides in the SERVER_LAUNCHER_LAN_CHALLENGE header and
	// the client patches it back on (see NETWORK_LaunchBroadcast / the LAN pump in g_game.cpp).
	if ( ( bAllocateLANSocket == false ) && g_bSocketIsDualStack )
	{
		bool bBroadcastDualStack = false;
		g_LANBroadcastSocket = network_AllocateSocket( false, bBroadcastDualStack );
		if ( network_BindSocketToPort( g_LANBroadcastSocket, INADDR_ANY, 0, true, bBroadcastDualStack ) == false )
		{
			Printf( "NETWORK_Construct: Couldn't bind LAN broadcast socket; this server will not be visible on the LAN.\n" );
			closesocket( g_LANBroadcastSocket );
			g_LANBroadcastSocket = INVALID_SOCKET;
		}
		else if ( ioctlsocket( g_LANBroadcastSocket, FIONBIO, &ulArg ) == -1 )
			printf( "network_AllocateSocket: ioctl FIONBIO: %s", strerror( errno ));
	}

	// [BB] Get and save our local IP.
	if ( ( ulInAddr == INADDR_ANY ) || ( pszIPAddress == NULL ) )
		g_LocalAddress = NETWORK_GetLocalAddress( );
	// [BB] We are using a specified IP, so we don't need to figure out what IP we have, but just use the specified one.
	else
	{
		g_LocalAddress.LoadFromString( pszIPAddress );
		g_LocalAddress.usPort = htons ( NETWORK_GetLocalPort() );
	}

	// Print out our local IP address.
	Printf( "IP address %s\n", g_LocalAddress.ToString() );
}

void NETWORK_Construct( USHORT usPort, bool bAllocateLANSocket )
{
	// Initialize the Huffman buffer.
	HUFFMAN_Construct( );

	// [SB] Initialise the Zstandard contexts.
	network_InitZstd( );

	if ( !restart )
	{
#ifdef __WIN32__
		// [BB] Linux doesn't know WSADATA, so this may not be moved outside the ifdef.
		WSADATA			WSAData;
		if ( WSAStartup( 0x0101, &WSAData ))
			network_Error( "Winsock initialization failed!\n" );

		Printf( "Winsock initialization succeeded!\n" );
#endif

		// [rc4l] An offline launch (-offline, which a browser's build always is) opens no socket, and every send and receive finds none.
		// [rc4l] A browser build has no socket either, and sends and receives through features/net-webrtc instead.
		if ( zx::net::OfflineLaunch( ) || zx::webrtc::CarriesEverything( ))
		{
			g_NetworkSocket = INVALID_SOCKET;
			g_bLANSocketInvalid = true;
		}
		else
			network_OpenSockets( usPort, bAllocateLANSocket );
	}

	// Init our read buffer.
	// [BB] Vortex Cortex pointed us to the fact that the smallest huffman code is only 3 bits
	// and it turns into 8 bits when it's decompressed. Thus we need to allocate a buffer that
	// can hold the biggest possible size we may get after decompressing (aka Huffman decoding)
	// the incoming UDP packet.
	g_NetworkMessage.Init( ((MAX_UDP_PACKET * 8) / 3 + 1), BUFFERTYPE_READ );

	// If hosting, update the server GUI.
	if( NETWORK_GetState() == NETSTATE_SERVER )
		SERVERCONSOLE_UpdateIP( g_LocalAddress );

	// [BB] Initialize the checksum of the non-map lumps that need to be authenticated when connecting a new player.
	// [AK] This is also a list of lumps that cannot be modified by AUTHINFO.
	std::set<AUTHENTICATELUMP_s> lumpsToAuthenticate = {
		{ "COLORMAP", LAST_LUMP, ns_global },
		{ "PLAYPAL", LAST_LUMP, ns_global },
		{ "HTICDEFS", ALL_LUMPS, ns_global },
		{ "HEXNDEFS", ALL_LUMPS, ns_global },
		{ "STRFDEFS", ALL_LUMPS, ns_global },
		{ "DOOMDEFS", ALL_LUMPS, ns_global },
		{ "GLDEFS", ALL_LUMPS, ns_global },
		{ "DECORATE", ALL_LUMPS, ns_global },
		{ "LOADACS", ALL_LUMPS, ns_global },
		{ "DEHACKED", ALL_LUMPS, ns_global },
		{ "GAMEMODE", ALL_LUMPS, ns_global },
		{ "MAPINFO", ALL_LUMPS, ns_global },
		// [Doruk-Aksoy] Read in place of the same file's MAPINFO (G_ParseMapInfo), so it is protected as well.
		{ "ZMAPINFO", ALL_LUMPS, ns_global },
		{ "UMAPINFO", ALL_LUMPS, ns_global },
		{ "AUTHINFO", ALL_LUMPS, ns_global },
		{ "VOTEINFO", ALL_LUMPS, ns_global },
		{ "MEDALDEF", ALL_LUMPS, ns_global },
		// [Doruk-Aksoy] features/actor-sync: a synced key travels by its place in its class's declarations.
		{ "FUASYNC", ALL_LUMPS, ns_global }
	};

	// [AK] Add all "ALLYA" and "ENEMA" sprites to the authentication list.
	network_AddSpritesToList( lumpsToAuthenticate, "ALLY", { 'A' }, LAST_LUMP );
	network_AddSpritesToList( lumpsToAuthenticate, "ENEM", { 'A' }, LAST_LUMP );

	// [AK] Parse any loaded AUTHINFO lumps, which might add new lumps to the authentication list.
	if ( Wads.CheckNumForName( "AUTHINFO" ) != -1 )
	{
		std::set<AUTHENTICATELUMP_s> customLumpsToAuthenticate;
		int currentLump, lastLump = 0;

		Printf( "Authenticating custom protected lumps.\n" );

		while (( currentLump = Wads.FindLump( "AUTHINFO", &lastLump )) != -1 )
		{
			FScanner sc( currentLump );

			while ( sc.GetString( ) )
			{
				std::set<AUTHENTICATELUMP_s> parsedLumps;
				FString nameSpaceText;
				bool adding = false;

				if ( stricmp( sc.String, "clearlumps" ) == 0 )
				{
					customLumpsToAuthenticate.clear( );
					continue;
				}
				else if (( stricmp( sc.String, "addlump" ) == 0 ) || ( stricmp( sc.String, "removelump" ) == 0 ))
				{
					AUTHENTICATELUMP_s authenticatingLump;

					adding = ( stricmp( sc.String, "addlump" ) == 0 );
					nameSpaceText = authenticatingLump.GetNameSpace( sc );

					sc.MustGetString( );
					authenticatingLump.Name = sc.String;

					// [AK] Parse the authentication mode if adding a new lump.
					if ( adding )
						network_ParseLumpAuthenticationMode( sc, authenticatingLump.Mode );

					parsedLumps.insert( authenticatingLump );
				}
				else if (( stricmp( sc.String, "addsprites" ) == 0 ) || ( stricmp( sc.String, "removesprites" ) == 0 ))
				{
					std::set<char> frames;
					LumpAuthenticationMode mode = LAST_LUMP;

					adding = ( stricmp( sc.String, "addsprites" ) == 0 );
					nameSpaceText = "sprite";

					sc.MustGetString( );

					// [AK] The sprite's name must be four characters long.
					if ( sc.StringLen != 4 )
						sc.ScriptError( "Invalid sprite name \"%s\". It must be 4 characters long.", sc.String );

					const FString spriteName = sc.String;
					sc.MustGetString( );

					// [AK] Parse the listed frames, unless "all" of them should be authenticated.
					if ( stricmp( sc.String, "all" ) != 0 )
					{
						for ( int i = 0; i < sc.StringLen; i++ )
						{
							sc.String[i] = toupper( sc.String[i] );

							if ( static_cast<unsigned>( sc.String[i] - 'A' ) >= MAX_SPRITE_FRAMES )
								sc.ScriptError( "Invalid sprite frame '%c'.", sc.String[i] );

							frames.insert( sc.String[i] );
						}
					}

					// [AK] Parse the authentication mode if adding new sprites.
					if ( adding )
						network_ParseLumpAuthenticationMode( sc, mode );

					network_AddSpritesToList( parsedLumps, spriteName.GetChars( ), frames, mode );
				}
				else
				{
					sc.ScriptError( "Unknown option '%s', on line %d in AUTHINFO.", sc.String, sc.Line );
				}

				for ( std::set<AUTHENTICATELUMP_s>::iterator it = parsedLumps.begin( ); it != parsedLumps.end( ); it++ )
				{
					// [AK] Engineside protected lumps like COLORMAP, PLAYPAL, DECORATE, etc. cannot be modified
					// or removed. Technically speaking, it shouldn't be possible to remove these lumps anyways
					// because they're in a separate list, but the user should at least be made aware of this.
					if ( lumpsToAuthenticate.find( *it ) != lumpsToAuthenticate.end( ))
					{
						sc.ScriptMessage( "\"%s\" is an engineside protected lump and cannot be %s.", it->Name.c_str( ), adding ? "modified" : "removed" );
						continue;
					}

					if ( adding )
					{
						auto result = customLumpsToAuthenticate.insert( *it );

						// [AK] If this lump is already on the list, just update the authentication mode (elements
						// within a set are constant, so the existing entry must be removed first, and the new entry
						// added in afterward). Also print a message to indicate that the lump was defined twice.
						if ( result.second == false )
						{
							customLumpsToAuthenticate.erase( *it );
							customLumpsToAuthenticate.insert( *it );

							sc.ScriptMessage( "\"%s\" in the %s namespace is already on the authentication list.", it->Name.c_str( ), nameSpaceText.GetChars( ));
						}
					}
					else
					{
						customLumpsToAuthenticate.erase( *it );
					}
				}
			}
		}

		// [AK] Append the new lumps to the authentication list.
		if ( customLumpsToAuthenticate.size( ) > 0 )
			lumpsToAuthenticate.insert( customLumpsToAuthenticate.begin( ), customLumpsToAuthenticate.end( ));
	}

	FString checksum, longChecksum;
	bool noProtectedLumpsAutoloaded = true;
	// [Doruk-Aksoy] features/stock-extras -- each stock extra's protected lumps hash apart from the rest, so a client may leave it out but never change it.
	std::vector<std::string> extraChecksums( zx::stockextras::kStockExtraCount );

	// [BB] All precompiled ACS libraries need to be authenticated. The only way to find all of them
	// at this point is to parse all LOADACS lumps.
	{
		int lump, lastlump = 0;
		while ((lump = Wads.FindLump ("LOADACS", &lastlump)) != -1)
		{
			FScanner sc(lump);
			while (sc.GetString())
			{
				NETWORK_AddLumpForAuthentication ( Wads.CheckNumForName (sc.String, ns_acslibrary) );
			}
		}
	}

	// [BB] First check the lumps that were marked for authentication while initializing. This
	// includes for example those lumps included by DECORATE lumps. It's much easier to mark those
	// lumps while the engine parses the DECORATE code than trying to find all included lumps from
	// the DECORATE lumps directly.
	for ( unsigned int i = 0; i < g_LumpNumsToAuthenticate.Size(); ++i )
	{
		if ( network_HashStockExtraLump( g_LumpNumsToAuthenticate[i], extraChecksums ))
			continue;
		if ( !network_GenerateLumpMD5HashAndWarnIfNeeded( g_LumpNumsToAuthenticate[i], Wads.GetLumpFullName (g_LumpNumsToAuthenticate[i]), checksum ) )
			noProtectedLumpsAutoloaded = false;
		longChecksum += checksum;

		// [TP] The wad that had this lump is no longer optional.
		Wads.LumpIsMandatory( g_LumpNumsToAuthenticate[i] );
	}

	for ( auto it = lumpsToAuthenticate.begin(); it != lumpsToAuthenticate.end(); it++ )
	{
		switch ( it->Mode ){
			case LAST_LUMP:
				int lump;

				// [AK] Check for the lump in the proper namespace, this isn't always limited to the global namespace.
				lump = Wads.CheckNumForName( it->Name.c_str(), it->NameSpace );

				// [BB] Possibly we find the COLORMAP lump only in the colormaps name space.
				if ( ( lump == -1 ) && ( it->Name.compare( "COLORMAP" ) == 0 ) )
					lump = Wads.CheckNumForName("COLORMAP", ns_colormaps);
				if ( lump == -1 )
				{
					Printf ( PRINT_BOLD, "Warning: Can't find lump %s for authentication!\n", it->Name.c_str() );
					continue;
				}
				if ( network_HashStockExtraLump( lump, extraChecksums ))
					continue;
				if ( !network_GenerateLumpMD5HashAndWarnIfNeeded( lump, it->Name.c_str(), checksum ) )
					noProtectedLumpsAutoloaded = false;

				// [AK] Check if we're trying to authenticate a duplicate lump.
				network_CheckIfDuplicateLump( lump );

				// [TP] The wad that had this lump is no longer optional.
				Wads.LumpIsMandatory( lump );

				// [BB] To make Doom and Freedoom network compatible, substitue the Freedoom PLAYPAL/COLORMAP hash
				// by the corresponding Doom hash.
				// [SB] Use a list of the hashes instead of a long chain of conditions.
				// 4804c7f34b5285c334a7913dd98fae16 Doom PLAYPAL hash
				// 061a4c0f80aa8029f2c1bc12dc2e261e Doom COLORMAP hash
				if ( stricmp ( it->Name.c_str(), "PLAYPAL" ) == 0 && std::find( g_FreedoomPlayPalHashes.cbegin(), g_FreedoomPlayPalHashes.cend(), checksum.GetChars() ) != g_FreedoomPlayPalHashes.cend() )
					checksum = "4804c7f34b5285c334a7913dd98fae16";
				else if ( stricmp ( it->Name.c_str(), "COLORMAP" ) == 0 && std::find( g_FreedoomColormapHashes.cbegin(), g_FreedoomColormapHashes.cend(), checksum.GetChars() ) != g_FreedoomColormapHashes.cend() )
					checksum = "061a4c0f80aa8029f2c1bc12dc2e261e";

				longChecksum += checksum;
				break;

			case ALL_LUMPS:
				int workingLump, lastLump;
				lastLump = 0;

				// [AK] We need to find lumps across all namespaces, as this isn't always limited to the global namespace.
				while (( workingLump = Wads.FindLump( it->Name.c_str(), &lastLump, true )) != -1 )
				{
					// [AK] Skip this lump if it doesn't belong in the proper namespace.
					if ( Wads.GetLumpNamespace( workingLump ) != it->NameSpace )
						continue;

					if ( network_HashStockExtraLump( workingLump, extraChecksums ))
						continue;

					// [Doruk-Aksoy] features/mapinfo-auth -- an IWAD's own UMAPINFO keeps no one out.
					if ( stricmp( it->Name.c_str(), "UMAPINFO" ) == 0
						&& !zx::mapinfoauth::ComputeUMapInfoCompared( Wads.GetParentWad( Wads.GetWadnumFromLumpnum( workingLump )), FWadCollection::IWAD_FILENUM ))
						continue;

					if ( !network_GenerateLumpMD5HashAndWarnIfNeeded( workingLump, it->Name.c_str(), checksum ) )
						noProtectedLumpsAutoloaded = false;

					// [AK] Check if we're trying to authenticate a duplicate lump.
					network_CheckIfDuplicateLump( workingLump );

					// [BB] To make Doom and Freedoom network compatible, we need to ignore its DEHACKED lump.
					// Since this lump only changes some strings, this should cause no problems.
					// [SB] Use a list of the hashes instead of a long chain of conditions.
					if ( stricmp ( it->Name.c_str(), "DEHACKED" ) == 0 && std::find( g_FreedoomDehackedHashes.cbegin(), g_FreedoomDehackedHashes.cend(), checksum.GetChars() ) != g_FreedoomDehackedHashes.cend() )
						continue;

					// [TP] The wad that had this lump is no longer optional.
					Wads.LumpIsMandatory( workingLump );
					longChecksum += checksum;
				}
				break;
		}
	}
	// [Doruk-Aksoy] features/stock-extras -- demos judge the main lumps alone, and a join any of the strings with the extras this side loaded, its own first.
	CMD5Checksum::GetMD5( reinterpret_cast<const BYTE *>(longChecksum.GetChars()), longChecksum.Len(), g_lumpsAuthenticationMainChecksum );
	g_lumpsAuthenticationAccepted.Clear( );
	for ( const std::string &accepted : zx::stockextras::ComputeStockExtraAuthStrings( longChecksum.GetChars( ), extraChecksums ))
	{
		FString md5;
		CMD5Checksum::GetMD5( reinterpret_cast<const BYTE *>( accepted.c_str( )), static_cast<int>( accepted.size( )), md5 );
		g_lumpsAuthenticationAccepted.Push( md5 );
	}
	g_lumpsAuthenticationChecksum = g_lumpsAuthenticationAccepted[0];

	// [AK] If we needed to authenticate any duplicate lumps, either throw a fatal error if we're
	// the server, or just print a warning message that urges modders to fix them.
	if ( g_bDuplicateLumpAuthenticated )
	{
		FString message = "There are files containing duplicate lumps that require authentication. ";

		if ( NETWORK_GetState() == NETSTATE_SERVER )
		{
			message.AppendFormat( "Please resolve these issues before hosting again.\n" );
			I_FatalError( "%s", message.GetChars() );
		}

		message.AppendFormat( "These issues must be resolved if you plan on hosting these files in online games.\n" );
		Printf( TEXTCOLOR_RED "%s", message.GetChars() );
	}

	// [AK] We're done with authentication now, clear the duplicate lump lists to save memory.
	DuplicateLumps.Clear( );
	DuplicateLumpFilenames.Clear( );

	// [BB] Warn the user about problematic auto-loaded files.
	if ( noProtectedLumpsAutoloaded == false )
	{
		Printf ( PRINT_BOLD, "Warning: Above auto-loaded files contain protected lumps.\n" );
		if ( Args->CheckParm( "-host" ) )
			Printf ( PRINT_BOLD, "Clients without these files can't connect to this server.\n" );
		else
			Printf ( PRINT_BOLD, "You can't connect to servers that don't have these files loaded.\n" );
	}

	// [BB] Initialize the actor network class indices.
	g_ActorNetworkIndexClassPointerMap.Clear();
	for ( unsigned int i = 0; i < PClass::m_Types.Size(); i++ )
	{
		PClass* cls = PClass::m_Types[i];
		if ( (cls->IsDescendantOf(RUNTIME_CLASS(AActor)))
		     // [BB] The server only binaries don't know DynamicLight and derived classes.
		     && !(cls->IsDescendantOf(PClass::FindClass("DynamicLight"))) )
			cls->ActorNetworkIndex = 1 + g_ActorNetworkIndexClassPointerMap.Push ( cls );
		else
			cls->ActorNetworkIndex = 0;
	}

	// [BB] Initialize the GeoIP database.
	if( NETWORK_GetState() == NETSTATE_SERVER )
	{
#ifdef __unix__
		if ( FileExists ( "/usr/share/GeoIP/GeoIP.dat" ) )
		  g_GeoIPDB = GeoIP_open ( "/usr/share/GeoIP/GeoIP.dat", GEOIP_STANDARD );
		else if ( FileExists ( "/usr/local/share/GeoIP/GeoIP.dat" ) )
		  g_GeoIPDB = GeoIP_open ( "/usr/local/share/GeoIP/GeoIP.dat", GEOIP_STANDARD );
#endif
		if ( g_GeoIPDB == NULL )
			g_GeoIPDB = GeoIP_new ( GEOIP_STANDARD );
		if ( g_GeoIPDB != NULL )
			Printf( "GeoIP initialized.\n" );
		else
			Printf( "GeoIP initialization failed.\n" );
	}

	// [TP] Wads containing maps cannot be optional wads so check that now.
	for ( unsigned int i = 0; i < wadlevelinfos.Size(); i++ )
	{
		level_info_t& info = wadlevelinfos[i];
		int lumpnum;
		FString error;

		// [Doruk-Aksoy] features/map-lookup -- a pk3's map file is found by its lump, as opening each one unpacked every embedded wad at launch.
		if ( P_FindMap( info.MapName, lumpnum, &error ))
		{
			// [TP] The wad that had this map is no longer optional.
			if ( lumpnum != -1 )
				Wads.LumpIsMandatory( lumpnum );
		}
		else if ( error.IsNotEmpty( ))
		{
			// [TP] Might as well warn the user now that we're here.
			Printf( "NETWORK_Construct: " TEXTCOLOR_RED "WARNING: Cannot open map %s: %s\n",
				info.MapName.GetChars(), error.GetChars() );
		}
	}

	// [RC/BB] Init the list of PWADs.
	// [SB] Moved this here so that WADs containing maps are correctly marked as authenticated.
	network_InitPWADList( );

	// Call NETWORK_Destruct() when Skulltag closes.
	atterm( NETWORK_Destruct );

	Printf( "UDP Initialized.\n" );

	// [BB] Now that the network is initialized, set up what's necessary
	// to communicate with the authentication server.
}

//*****************************************************************************
//
void NETWORK_Destruct( void )
{
	// [Doruk-Aksoy] The hashing threads finish before the process does.
	network_TakePWADHashes( );

	// [rc4l] features/net-transport: the receive thread stops before anything it reads into goes.
	zx::nettransport::StopReceiveThread( );

	// [rc4l] features/net-webrtc: browser connections close with the sockets.
	zx::webrtc::Shutdown( );

	// Free the network message buffer.
	g_NetworkMessage.Free();

	// [BB] Delete the GeoIP database.
	GeoIP_delete ( g_GeoIPDB );
	g_GeoIPDB = NULL;

	// [BB] This needs to be cleared since we assume it to be empty during a restart.
	g_LumpNumsToAuthenticate.Clear();

	// [rc4l] Release the LAN broadcast socket if we opened one.
	if ( g_LANBroadcastSocket != INVALID_SOCKET )
	{
		closesocket( g_LANBroadcastSocket );
		g_LANBroadcastSocket = INVALID_SOCKET;
	}

	// [SB] Destroy the Zstandard contexts.
	network_DestructZstd();
}

//*****************************************************************************
// [SB]
// [KI] Ported from zandronum@65c18dca9d3cd2a2f9624dc90daa56991ecac303: the contexts, the zstddict lump and its dictionary id, an invalid or missing lump reported and compression running without one.
static void network_InitZstd( void )
{
	// [Doruk-Aksoy] A restart builds them in net_zstd_level's callback before NETWORK_Construct builds them again, so the held ones go first.
	network_DestructZstd( );
	g_zstdCctx = ZSTD_createCCtx( );
	g_zstdDctx = ZSTD_createDCtx( );

	int lumpnum = Wads.CheckNumForName( "zstddict" );
	if ( lumpnum != -1 )
	{
		auto lump = Wads.ReadLump( lumpnum );
		g_zstdDictId = ZSTD_getDictID_fromDict( lump.GetMem(), lump.GetSize() );
		if ( g_zstdDictId == 0 )
		{
			Printf( TEXTCOLOR_YELLOW "The Zstandard dictionary is invalid!\n" );
			return;
		}

		g_zstdCdict = ZSTD_createCDict( lump.GetMem(), lump.GetSize(), net_zstd_level );
		g_zstdDdict = ZSTD_createDDict( lump.GetMem(), lump.GetSize() );

		DPrintf( "Using Zstandard dictionary with ID %08x\n", g_zstdDictId );
	}
	else
	{
		Printf( TEXTCOLOR_YELLOW "No Zstandard dictionary could be loaded!\n" );
	}
}

//*****************************************************************************
// [SB]
// [KI] Ported from zandronum@899256bbdabd2b9bd3e69f7c72cfeb9f39faed5a: freeing in reverse of creation, each pointer nulled so a net_zstd_level change can rebuild them.
static void network_DestructZstd( void )
{
	ZSTD_freeDDict( g_zstdDdict );
	g_zstdDdict = nullptr;
	ZSTD_freeCDict( g_zstdCdict );
	g_zstdCdict = nullptr;
	ZSTD_freeDCtx( g_zstdDctx );
	g_zstdDctx = nullptr;
	ZSTD_freeCCtx( g_zstdCctx );
	g_zstdCctx = nullptr;
}

//*****************************************************************************
//
// [rc4l] features/net-transport: every held outgoing packet whose time has come, sent and counted as NETWORK_LaunchPacket counts its own.
static void network_SendHeldPackets( void )
{
	zx::nettransport::HeldPacket held;
	while ( zx::nettransport::TakeDueOutbound( held ))
	{
		if ( g_NetworkSocket == INVALID_SOCKET || held.bytes.empty( ))
			continue;
		const LONG lSent = sendto( g_NetworkSocket, reinterpret_cast<const char *>( held.bytes.data( )), static_cast<int>( held.bytes.size( )), 0,
			reinterpret_cast<const sockaddr *>( held.address.data( )), held.addressLength );
		ZX_COUNT( "net/held_released", "packets", 1 );
		if ( lSent <= 0 )
		{
#ifdef __WIN32__
			const int iError = WSAGetLastError( );
#else
			const int iError = errno;
#endif
			ZX_COUNT( "net/held_send_failed", "packets", 1 );
			Printf( "NETWORK: a packet held for fua_net_fakeping failed to send (error %d, %d-byte address)\n", iError, held.addressLength );
			continue;
		}
		ZX_COUNT( "net/bytes_out", "bytes", lSent );
		ZX_COUNT( "net/packets_out", "packets", 1 );
		if ( NETWORK_GetState( ) == NETSTATE_SERVER )
			SERVER_STATISTIC_AddToOutboundDataTransfer( lSent );
	}
}

// [rc4l] features/net-transport: every packet waiting on the socket held for the fake ping (or dropped), then the oldest due one into g_ucHuffmanBuffer and From; its size, or 0 with none due.
// [rc4l] One raw datagram into g_ucHuffmanBuffer: from a server's receive thread when it runs, else straight off the socket, with when it arrived.
static LONG network_ReceiveRaw( sockaddr_storage &From, INT &iFromLength, unsigned &arrivalMs )
{
	// [rc4l] The queue also holds what came over WebRTC, so it is read first, and the socket only when no thread reads it.
	const LONG lQueued = zx::nettransport::TakeDatagram( g_ucHuffmanBuffer, sizeof( g_ucHuffmanBuffer ), &From, sizeof( From ), iFromLength, arrivalMs );
	if (( lQueued > 0 ) || zx::nettransport::ReceiveThreadRunning( ) || ( g_NetworkSocket == INVALID_SOCKET ))
		return lQueued;
	arrivalMs = I_MSTime( );
#ifdef	WIN32
	return recvfrom( g_NetworkSocket, (char *)g_ucHuffmanBuffer, sizeof( g_ucHuffmanBuffer ), 0, reinterpret_cast<sockaddr *>( &From ), &iFromLength );
#else
	return recvfrom( g_NetworkSocket, (char *)g_ucHuffmanBuffer, sizeof( g_ucHuffmanBuffer ), 0, reinterpret_cast<sockaddr *>( &From ), (socklen_t *)&iFromLength );
#endif
}

static LONG network_TakeHeldInbound( sockaddr_storage &From, INT &iFromLength )
{
	for ( ;; )
	{
		sockaddr_storage	Waiting;
		INT					iWaitingLength = sizeof( Waiting );
		unsigned			arrivalMs;
		const LONG lGot = network_ReceiveRaw( Waiting, iWaitingLength, arrivalMs );
		if ( lGot <= 0 )
			break;
		zx::nettransport::HoldInbound( g_ucHuffmanBuffer, lGot, &Waiting, iWaitingLength );
	}

	zx::nettransport::HeldPacket held;
	if ( !zx::nettransport::TakeDueInbound( held ) || held.bytes.size( ) > sizeof( g_ucHuffmanBuffer ) || held.address.size( ) > sizeof( From ))
		return 0;
	memcpy( g_ucHuffmanBuffer, held.bytes.data( ), held.bytes.size( ));
	memcpy( &From, held.address.data( ), held.address.size( ));
	iFromLength = held.addressLength;
	// [rc4l] A held datagram arrives when its fake delay lets it go.
	g_ulArrivalMS = I_MSTime( );
	return static_cast<LONG>( held.bytes.size( ));
}

//*****************************************************************************
// [KI] Ported from zandronum@4d4ee5553ee0d2e8e22fdc0b3578f9d1e69a39e7 with zandronum@7ca4cb9b4d9b98e27b09341b15c83f3acaaa595e: one received datagram into g_NetworkMessage, decompressed as zstd when its first four bytes say so and Huffman-decoded otherwise.
static ULONG network_DecodeDatagram( LONG lNumBytes )
{
	g_receivedWireSize = static_cast<unsigned>( lNumBytes );
	if ( zx::nettransport::ComputeIsZstdFrame( g_ucHuffmanBuffer, lNumBytes ))
	{
		size_t zstdResult;

		if ( g_zstdDdict != nullptr )
			zstdResult = ZSTD_decompress_usingDDict( g_zstdDctx, g_NetworkMessage.pbData, g_NetworkMessage.ulMaxSize, g_ucHuffmanBuffer, lNumBytes, g_zstdDdict );
		else
			zstdResult = ZSTD_decompressDCtx( g_zstdDctx, g_NetworkMessage.pbData, g_NetworkMessage.ulMaxSize, g_ucHuffmanBuffer, lNumBytes );

		if ( ZSTD_isError( zstdResult ))
		{
			Printf( "network_DecodeDatagram: Zstandard decompression error! '%s'\n", ZSTD_getErrorName( zstdResult ));
			return 0;
		}

		g_NetworkMessage.ulCurrentSize = static_cast<ULONG>( zstdResult );
		g_NetworkMessage.ByteStream.pbStream = g_NetworkMessage.pbData;
		g_NetworkMessage.ByteStream.pbStreamEnd = g_NetworkMessage.ByteStream.pbStream + g_NetworkMessage.ulCurrentSize;
		g_NetworkMessage.ByteStream.bitBuffer = NULL;
		g_NetworkMessage.ByteStream.bitShift = -1;

		// [AK] Clients add the size of the packet to the number of bytes received.
		if (( NETWORK_GetState( ) == NETSTATE_CLIENT ) && ( g_AddressFrom.Compare( CLIENT_GetServerAddress( ))))
			CLIENTSTATISTICS_AddToBytesReceived( g_NetworkMessage.ulCurrentSize, lNumBytes, true );

		return g_NetworkMessage.ulCurrentSize;
	}

	const ULONG ulDecoded = NETWORK_DecodeIntoMessage( g_ucHuffmanBuffer, lNumBytes, g_NetworkMessage );

	// [AK] Clients add the size of the packet to the number of bytes received.
	if (( NETWORK_GetState( ) == NETSTATE_CLIENT ) && ( g_AddressFrom.Compare( CLIENT_GetServerAddress( ))))
		CLIENTSTATISTICS_AddToBytesReceived( ulDecoded, lNumBytes, false );

	return ulDecoded;
}

// [Doruk-Aksoy] One datagram as it arrives, raw into g_ucHuffmanBuffer and From with g_ulArrivalMS set: its size, or 0 with none.
static LONG network_ReceiveOne( sockaddr_storage &From, INT &iFromLength )
{
	LONG lNumBytes;

	// [rc4l] features/net-transport: under a fake ping or loss, what is due goes out and the oldest due packet in is the one read.
	if ( zx::nettransport::ConditionsOn( ))
	{
		network_SendHeldPackets( );
		lNumBytes = network_TakeHeldInbound( From, iFromLength );
	}
	else
	{
		unsigned arrivalMs;
		lNumBytes = network_ReceiveRaw( From, iFromLength, arrivalMs );
		if ( lNumBytes > 0 )
			g_ulArrivalMS = arrivalMs;
	}

	// [rc4l] Every packet in, for features/telemetry's net counters.
	if ( lNumBytes > 0 )
	{
		ZX_COUNT( "net/bytes_in", "bytes", lNumBytes );
		ZX_COUNT( "net/packets_in", "packets", 1 );
	}
	return lNumBytes;
}

// [Doruk-Aksoy] The oldest deferred datagram back into g_ucHuffmanBuffer and From, g_ulArrivalMS its arrival: its size, or 0 with none.
static LONG network_TakeDeferred( sockaddr_storage &From, INT &iFromLength )
{
	zx::nettransport::HeldPacket held;
	if ( !zx::nettransport::ComputeTakeDuePacket( g_DeferredInbound, LLONG_MAX, held ) || held.bytes.size( ) > sizeof( g_ucHuffmanBuffer ) || held.address.size( ) > sizeof( From ))
		return 0;
	memcpy( g_ucHuffmanBuffer, held.bytes.data( ), held.bytes.size( ));
	memcpy( &From, held.address.data( ), held.address.size( ));
	iFromLength = held.addressLength;
	g_ulArrivalMS = static_cast<unsigned>( held.releaseMs );
	return static_cast<LONG>( held.bytes.size( ));
}

int NETWORK_GetPackets( void )
{
	// [rc4l] The netcode runs on the main thread, where a server's tick and a client's inline tic read what arrives; untimed, since a server's wait polls it about 28 times a tic.
	ZX_SEAM_UNTIMED( "net/receive", Main );
	LONG				lNumBytes;
	// [rc4l] BIG ENOUGH FOR THE FAMILY THAT ACTUALLY ARRIVES.
	//
	// A plain sockaddr is sixteen bytes and a sockaddr_in6 is twenty-eight, so once the socket went
	// dual-stack every recvfrom failed outright with WSAEFAULT: the kernel will not write a v6 sender
	// into a v4-sized buffer, and it refuses rather than truncating. The symptom is the whole of
	// networking silently dead behind a warning, because there is no packet to point at.
	sockaddr_storage	SocketFrom;
	INT					iSocketFromLength;

	iSocketFromLength = sizeof( SocketFrom );

	// [BB] If the socket is invalid, there is no point in trying to use it.
	if ( !network_HasTransport( ))
		return ( 0 );

	// [Doruk-Aksoy] What a client set aside while a tic ran arrived before anything still on the socket, so it is read first.
	lNumBytes = network_TakeDeferred( SocketFrom, iSocketFromLength );
	if ( lNumBytes <= 0 )
	{
		iSocketFromLength = sizeof( SocketFrom );
		lNumBytes = network_ReceiveOne( SocketFrom, iSocketFromLength );
	}

	return network_TakeDatagram( lNumBytes, SocketFrom );
}

//*****************************************************************************
//
void NETWORK_DeferPackets( void )
{
	ZX_SEAM_UNTIMED( "net/receive", Main );
	if ( g_NetworkSocket == INVALID_SOCKET )
		return;

	for ( ;; )
	{
		sockaddr_storage	SocketFrom;
		INT					iSocketFromLength = sizeof( SocketFrom );
		const LONG lNumBytes = network_ReceiveOne( SocketFrom, iSocketFromLength );
		// [Doruk-Aksoy] A socket error is reported as a parse would report it, and ends the drain as it ends one.
		if ( lNumBytes <= 0 )
		{
			if ( lNumBytes < 0 )
				network_TakeDatagram( lNumBytes, SocketFrom );
			break;
		}
		if ( !zx::nettransport::ComputeAdmitDatagram( g_DeferredInbound, DEFERRED_INBOUND_CAPACITY ))
		{
			ZX_COUNT( "net/deferred_dropped", "packets", 1 );
			continue;
		}
		zx::nettransport::ComputeHoldPacket( g_DeferredInbound, g_ulArrivalMS, 0, g_ucHuffmanBuffer, lNumBytes,
			reinterpret_cast<const unsigned char *>( &SocketFrom ), iSocketFromLength );
		ZX_COUNT( "net/deferred", "packets", 1 );
	}
}

//*****************************************************************************
//
void NETWORK_ForgetDeferredPackets( void )
{
	g_DeferredInbound.queue.clear( );
}

//*****************************************************************************
//
int NETWORK_GetLANPackets( void )
{
	// [BB] If we know that there is a problem with the socket don't try to use it.
	if ( g_bLANSocketInvalid )
		return 0;

	LONG				lNumBytes;
	// [rc4l] Room for a v6 sender, for the reason spelled out in NETWORK_GetPackets above.
	sockaddr_storage	SocketFrom;
	INT					iSocketFromLength;

    iSocketFromLength = sizeof( SocketFrom );

#ifdef	WIN32
	lNumBytes = recvfrom( g_LANSocket, (char *)g_ucHuffmanBuffer, sizeof( g_ucHuffmanBuffer ), 0, reinterpret_cast<sockaddr *>( &SocketFrom ), &iSocketFromLength );
#else
	lNumBytes = recvfrom( g_LANSocket, (char *)g_ucHuffmanBuffer, sizeof( g_ucHuffmanBuffer ), 0, reinterpret_cast<sockaddr *>( &SocketFrom ), (socklen_t *)&iSocketFromLength );
#endif

	return network_TakeDatagram( lNumBytes, SocketFrom );
}

//*****************************************************************************
//
// [rc4l] Adapted from zandronum@89e8f15b6b145790be7035d73c0cc88e0e22c496: what both sockets share once a datagram or an error came off them, from our own receives, which keep a v6 sender and the fake conditions' held packets.
static int network_TakeDatagram( LONG lNumBytes, const sockaddr_storage &SocketFrom )
{
	// If the number of bytes returned is -1, an error has occured.
	if ( lNumBytes == -1 )
	{
#ifdef __WIN32__
		errno = WSAGetLastError( );

		// [rc4l] Ported from zandronum@bde6d45f00092c30d40cd17648978ac6a72de8d9: the messages name the function that prints them.
		if ( errno == WSAEMSGSIZE )
		{
			NETADDRESS_s from;
			from.LoadFromSocketAddress( reinterpret_cast<const sockaddr &>( SocketFrom ));
			Printf( "network_TakeDatagram: WARNING! Oversized packet from %s\n", from.ToString( ));
		}
		// [AK] Don't print an error message when the connection is blocked or reset.
		else if (( errno != WSAEWOULDBLOCK ) && ( errno != WSAECONNRESET ))
			Printf( "network_TakeDatagram: WARNING!: Error #%d: %s\n", errno, strerror( errno ));
#else
		// [AK] Don't print an error message when the connection is blocked or refused.
		if (( errno != EWOULDBLOCK ) && ( errno != ECONNREFUSED ))
			Printf( "network_TakeDatagram: WARNING!: Error #%d: %s\n", errno, strerror( errno ));
#endif
		return 0;
	}

	// No packets or an error, so don't process anything.
	if ( lNumBytes <= 0 )
		return 0;

	// Record this for our statistics window.
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		SERVER_STATISTIC_AddToInboundDataTransfer( lNumBytes );

	// If the number of bytes we're receiving exceeds our buffer size, ignore the packet.
	if ( lNumBytes >= static_cast<LONG>( g_NetworkMessage.ulMaxSize ))
		return 0;

	// Store the IP address of the sender.
	g_AddressFrom.LoadFromSocketAddress( reinterpret_cast<const sockaddr &>( SocketFrom ));

	// [rc4l] Decoded into the message's own size, which the raw buffer's once let a crafted datagram write far past.
	return static_cast<int>( network_DecodeDatagram( lNumBytes ));
}

//*****************************************************************************
//
NETADDRESS_s NETWORK_GetFromAddress( void )
{
	return ( g_AddressFrom );
}

//*****************************************************************************
//
void NETWORK_LaunchPacket( NETBUFFER_s *buffer, NETADDRESS_s address, bool bUseZStd )
{
	ZX_SEAM_UNTIMED( "net/send", Main );
	int numBytesOut = sizeof( g_ucHuffmanBuffer );
	int numBytes = 0;

	buffer->ulCurrentSize = buffer->CalcSize();

	// Nothing to do.
	if ( buffer->ulCurrentSize == 0 )
		return;

	// [rc4l] With no socket (an offline launch), there is nothing to send through.
	if ( !network_HasTransport( ))
		return;

	// Convert the IP address to a socket address.
	// [rc4l] sockaddr_storage, big enough for a v6 address. sockaddr_in is 16 bytes and a v6
	// socket address is 28, so the old local could not hold what ToSocketAddress now writes.
	struct sockaddr_storage socketAddress;
	const int addressLength = address.ToSocketAddress( socketAddress, g_bSocketIsDualStack );

	// [KI] Ported from zandronum@32ff6e13bd13b4c843ef76e9ed1974a214154935 with zandronum@4d4ee5553ee0d2e8e22fdc0b3578f9d1e69a39e7 and zandronum@e877ce1dd86b0b65c4c3b1ea52ecb4e6b3eadc1c: zstd for a caller that asked and a packet at the threshold, Huffman otherwise, without 3.3's auth-server branch because ForkUnderA removed the auth server.
	bool bUsedZstd = false; // [SB]

	// [AK] Choose between compressing the packet using ZStd or Huffman.
	if ( zx::nettransport::ComputeShouldTryZstd( bUseZStd, buffer->ulCurrentSize, net_zstd_threshold ))
	{
		size_t zstdResult;
		if ( g_zstdCdict != nullptr )
			zstdResult = ZSTD_compress_usingCDict( g_zstdCctx, g_ucHuffmanBuffer, sizeof( g_ucHuffmanBuffer ), buffer->pbData, buffer->ulCurrentSize, g_zstdCdict );
		else
			zstdResult = ZSTD_compressCCtx( g_zstdCctx, g_ucHuffmanBuffer, sizeof( g_ucHuffmanBuffer ), buffer->pbData, buffer->ulCurrentSize, net_zstd_level );

		if ( ZSTD_isError( zstdResult ))
		{
			Printf( "NETWORK_LaunchPacket: Zstandard compression error! '%s'\n", ZSTD_getErrorName( zstdResult ) );
			return;
		}

		numBytesOut = static_cast<int>( zstdResult );
		bUsedZstd = true;
	}
	// [SB] net_zstd_smart will cause Huffman to be used if a packet's Zstandard-compressed size
	// is greater than its original uncompressed size.
	const bool bFellBackToHuffman = zx::nettransport::ComputeHuffmanFallback( bUsedZstd, net_zstd_smart, numBytesOut, buffer->ulCurrentSize );
	if ( bFellBackToHuffman )
	{
		numBytesOut = sizeof( g_ucHuffmanBuffer );
		HUFFMAN_Encode( (unsigned char *)buffer->pbData, g_ucHuffmanBuffer, buffer->ulCurrentSize, &numBytesOut );
	}
	bUsedZstd = zx::nettransport::ComputeUsedZstd( bUsedZstd, bFellBackToHuffman );

	// [Kaori-Chani] Published before the send, so a failed one leaves no stale size behind.
	g_lastLaunchWireSize = (unsigned)numBytesOut;
	g_lastLaunchUsedZstd = bUsedZstd;

	// [rc4l] features/net-webrtc: a browser's datagram leaves by its data channel, as every one a browser build sends does.
	if ( zx::webrtc::Send( address, g_ucHuffmanBuffer, numBytesOut ))
	{
		network_CountLaunched( buffer, address, numBytesOut, bUsedZstd );
		return;
	}

	// [rc4l] features/net-transport: under a fake ping or loss the packet waits its turn behind those held before it, or is dropped.
	if ( zx::nettransport::HoldOutbound( g_ucHuffmanBuffer, numBytesOut, &socketAddress, addressLength ))
	{
		// [KI] A held packet counts when it is held, with the wire size it will travel at, since this call never reaches the send below.
		if (( NETWORK_GetState( ) == NETSTATE_CLIENT ) && ( address.Compare( CLIENT_GetServerAddress( ))))
			CLIENTSTATISTICS_AddToBytesSent( buffer->ulCurrentSize, numBytesOut, bUsedZstd );
		network_SendHeldPackets( );
		return;
	}

	numBytes = sendto( g_NetworkSocket, (const char*)g_ucHuffmanBuffer, numBytesOut, 0, reinterpret_cast<sockaddr*>(&socketAddress), addressLength );

	// If sendto returns -1, there was an error.
	// [rc4l] Ported from zandronum@21ed9720a9d585be991a390beb960ebf7499eadb: a failed send returns on every platform, where POSIX went on to count -1 bytes sent.
	if ( numBytes == -1 )
	{
#ifdef __WIN32__
		int error = WSAGetLastError( );

		// Wouldblock is silent.
		if ( error != WSAEWOULDBLOCK )
		{
			switch ( error )
			{
				case WSAEACCES:
					Printf( "NETWORK_LaunchPacket: Error #%d, WSAEACCES: Permission denied for address: %s\n", error, address.ToString( ));
					break;
				case WSAEAFNOSUPPORT:
					Printf( "NETWORK_LaunchPacket: Error #%d, WSAEAFNOSUPPORT: Address %s incompatible with the requested protocol\n", error, address.ToString( ));
					break;
				case WSAEADDRNOTAVAIL:
					Printf( "NETWORK_LaunchPacket: Error #%d, WSAEADDRENOTAVAIL: Address %s not available\n", error, address.ToString( ));
					break;
				case WSAEHOSTUNREACH:
					Printf( "NETWORK_LaunchPacket: Error #%d, WSAEHOSTUNREACH: Address %s unreachable\n", error, address.ToString( ));
					break;
				default:
					Printf( "NETWORK_LaunchPacket: Error #%d\n", error );
					break;
			}
		}
#else
		// [AK] Don't print an error message when the connection is blocked or refused.
		if (( errno != EWOULDBLOCK ) && ( errno != ECONNREFUSED ))
		{
			Printf( "NETWORK_LaunchPacket: %s\n", strerror( errno ));
			Printf( "NETWORK_LaunchPacket: Address %s\n", address.ToString( ));
		}
#endif
		return;
	}

	network_CountLaunched( buffer, address, numBytes, bUsedZstd );
}

//*****************************************************************************
//
// [rc4l] A sent packet counted for features/telemetry, the server's statistics window and a client's own, by whichever way it left.
static void network_CountLaunched( const NETBUFFER_s *buffer, const NETADDRESS_s &address, int numBytes, bool bUsedZstd )
{
	// [rc4l] Every packet out, for features/telemetry's net counters.
	if ( numBytes > 0 )
	{
		ZX_COUNT( "net/bytes_out", "bytes", numBytes );
		ZX_COUNT( "net/packets_out", "packets", 1 );
	}

	// Record this for our statistics window.
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		SERVER_STATISTIC_AddToOutboundDataTransfer( numBytes );
	// [AK] Clients add the size of this packet to the number of bytes sent.
	else if (( NETWORK_GetState( ) == NETSTATE_CLIENT ) && ( address.Compare( CLIENT_GetServerAddress( ))))
		CLIENTSTATISTICS_AddToBytesSent( buffer->ulCurrentSize, numBytes, bUsedZstd );
}

//*****************************************************************************
//
// [rc4l] Broadcast a packet onto the LAN via the dedicated send-only v4 socket. Address is expected
// to be a v4 (subnet- or limited-) broadcast address on the LAN listen port. A no-op if we never
// opened the socket -- i.e. we are not a dual-stack server, in which case the caller should broadcast
// the ordinary way through NETWORK_LaunchPacket. Send errors are swallowed: a broadcast that goes
// nowhere is harmless and this runs once a second, so warning on it would only spam the console.
void NETWORK_LaunchBroadcast( NETBUFFER_s *pBuffer, NETADDRESS_s Address )
{
	INT		iNumBytesOut = sizeof( g_ucHuffmanBuffer );

	if ( g_LANBroadcastSocket == INVALID_SOCKET )
		return;

	pBuffer->ulCurrentSize = pBuffer->CalcSize();
	if ( pBuffer->ulCurrentSize == 0 )
		return;

	// Always a real sockaddr_in: this socket is AF_INET, never dual-stack, so ask for a v4 address.
	struct sockaddr_storage SocketAddress;
	const int iAddressLength = Address.ToSocketAddress( SocketAddress, false );

	HUFFMAN_Encode( (unsigned char *)pBuffer->pbData, g_ucHuffmanBuffer, pBuffer->ulCurrentSize, &iNumBytesOut );

	const LONG lNumBytes = sendto( g_LANBroadcastSocket, (const char*)g_ucHuffmanBuffer, iNumBytesOut, 0, reinterpret_cast<sockaddr*>( &SocketAddress ), iAddressLength );

	if ( ( lNumBytes >= 0 ) && ( NETWORK_GetState( ) == NETSTATE_SERVER ) )
		SERVER_STATISTIC_AddToOutboundDataTransfer( lNumBytes );
}

//*****************************************************************************
//
// [rc4l] Whether we hold a dedicated v4 broadcast socket. Only a dual-stack server opens one; a
// plain v4 game socket can broadcast by itself, so callers fall back to NETWORK_LaunchPacket.
bool NETWORK_CanBroadcastOnLAN( void )
{
	return ( g_LANBroadcastSocket != INVALID_SOCKET );
}

//*****************************************************************************
//
// [rc4l] Patch the port of the most-recently-received-from address. A LAN broadcast leaves the
// server's ephemeral send socket, so its source port is not the game port; the LAN pump calls this
// with the real game port carried in the SERVER_LAUNCHER_LAN_CHALLENGE header, so the browser stores
// an address that can actually be joined. usPort is a host-order port; g_AddressFrom keeps it in
// network order, matching how LoadFromSocketAddress fills it.
void NETWORK_OverrideFromAddressPort( USHORT usPort )
{
	g_AddressFrom.usPort = htons( usPort );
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

	// [rc4l] An offline launch opened no socket to ask, and has no address worth reporting, and nor has a browser.
	if ( zx::net::OfflineLaunch( ) || zx::webrtc::CarriesEverything( ))
		return NETADDRESS_s( );

#ifndef __WINE__
	gethostname( szBuffer, 512 );
#endif
	szBuffer[512-1] = 0;

	// Convert the host name to our local 
	bool ok;
	NETADDRESS_s Address ( szBuffer, &ok );

	iNameLength = sizeof( SocketAddress );
#ifndef	WIN32
	if ( getsockname ( g_NetworkSocket, (struct sockaddr *)&SocketAddress, (socklen_t *)&iNameLength) == -1 )
#else
	if ( getsockname ( g_NetworkSocket, (struct sockaddr *)&SocketAddress, &iNameLength ) == -1 )
#endif
	{
		Printf( "NETWORK_GetLocalAddress: Error getting socket name: %s", strerror( errno ));
	}

#ifndef _WIN32
	// [rc4l] gethostname()->gethostbyname() resolves to 127.0.0.1 on a stock macOS box: the machine's
	// own hostname maps to loopback, so the trick "succeeds" with a useless address and the old
	// SIOCGIFCONF fallback -- gated on ok==false AND #ifdef __unix__, which Apple does not define --
	// never corrected it. g_LocalAddress then stayed 127.0.0.1, which aims the LAN broadcast at
	// 127.255.255.255 rather than the real subnet. So whenever we do not yet hold a real, non-loopback
	// IPv4 address, walk the interfaces with getifaddrs (portable across macOS/BSD/Linux) and take the
	// first up, non-loopback IPv4 one.
	if ( ( ok == false ) || Address.bIsIPv6 || ( Address.abIP[0] == 127 ) )
	{
		struct ifaddrs *pInterfaces = NULL;
		if ( getifaddrs( &pInterfaces ) == 0 )
		{
			for ( struct ifaddrs *pInterface = pInterfaces; pInterface != NULL; pInterface = pInterface->ifa_next )
			{
				if ( ( pInterface->ifa_addr == NULL ) || ( pInterface->ifa_addr->sa_family != AF_INET ))
					continue;
				if ( ( pInterface->ifa_flags & IFF_UP ) == 0 )
					continue;
				if ( pInterface->ifa_flags & IFF_LOOPBACK )
					continue;

				const struct sockaddr_in *pAddr = reinterpret_cast<const struct sockaddr_in *>( pInterface->ifa_addr );
				const unsigned char *pOctets = reinterpret_cast<const unsigned char *>( &pAddr->sin_addr.s_addr );
				if ( pOctets[0] == 127 )
					continue;

				Address.abIP[0] = pOctets[0];
				Address.abIP[1] = pOctets[1];
				Address.abIP[2] = pOctets[2];
				Address.abIP[3] = pOctets[3];
				Address.bIsIPv6 = false;

				// [rc4l] Say it once, and again only if the answer CHANGES.
				//
				// This is a query function, and the browser calls it while drawing -- once per row,
				// per frame -- so an unconditional Printf here filled a macOS console with the same
				// line dozens of times a second and never stopped. It is a discovery message: what
				// is worth reading is the address we settled on, and later that it moved, not that
				// somebody asked again.
				{
					static unsigned char s_LastReported[4] = { 0, 0, 0, 0 };
					if (( s_LastReported[0] != pOctets[0] ) || ( s_LastReported[1] != pOctets[1] )
						|| ( s_LastReported[2] != pOctets[2] ) || ( s_LastReported[3] != pOctets[3] ))
					{
						s_LastReported[0] = pOctets[0];
						s_LastReported[1] = pOctets[1];
						s_LastReported[2] = pOctets[2];
						s_LastReported[3] = pOctets[3];
						Printf( "Using IP address %d.%d.%d.%d of interface %s as local address.\n",
							pOctets[0], pOctets[1], pOctets[2], pOctets[3], pInterface->ifa_name );
					}
				}
				break;
			}
			freeifaddrs( pInterfaces );
		}
	}
#endif

	NETADDRESS_s Named;
	Named.LoadFromSocketAddress( reinterpret_cast<const sockaddr &>( SocketAddress ));
	Address.usPort = Named.usPort;
	return ( Address );
}

//*****************************************************************************
//
NETADDRESS_s	NETWORK_GetCachedLocalAddress( void )
{
	return g_LocalAddress;
}

//*****************************************************************************
//
NETBUFFER_s *NETWORK_GetNetworkMessageBuffer( void )
{
	return ( &g_NetworkMessage );
}

//*****************************************************************************
// [SB]
// [KI] Ported from zandronum@65c18dca9d3cd2a2f9624dc90daa56991ecac303: the loaded dictionary's id for the connect handshake.
unsigned NETWORK_GetZstdDictId( void )
{
	return g_zstdDictId;
}

//*****************************************************************************
//
USHORT NETWORK_ntohs( ULONG ul )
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
//
ULONG NETWORK_GetBoundInAddr( void )
{
	return ( g_ulBoundInAddr );
}

//*****************************************************************************
//
unsigned NETWORK_GetArrivalMS( void )
{
	return ( g_ulArrivalMS );
}

//*****************************************************************************
// [Kaori-Chani] features/net-snapshot: what the last launched packet cost on the wire, against
// which a snapshot payload's built size is reported.
//
unsigned NETWORK_GetLastLaunchWireSize( void )
{
	return ( g_lastLaunchWireSize );
}

//*****************************************************************************
//
unsigned NETWORK_GetReceivedWireSize( void )
{
	return ( g_receivedWireSize );
}

//*****************************************************************************
//
bool NETWORK_GetLastLaunchUsedZstd( void )
{
	return ( g_lastLaunchUsedZstd );
}

//*****************************************************************************
//
void NETWORK_SetReceiveThread( bool bOn )
{
	if ( bOn )
		zx::nettransport::StartReceiveThread( static_cast<uintptr_t>( g_NetworkSocket ));
	else
		zx::nettransport::StopReceiveThread( );
}

//*****************************************************************************
// [BB] 
bool NETWORK_IsGeoIPAvailable ( void )
{
	return ( g_GeoIPDB != NULL );
}

//*****************************************************************************
// [BB/AK]
//*****************************************************************************
//
// [rc4l] Our own country table, used when no GeoIP database is present.
//
// The GeoIP library has always been compiled in and a database never shipped, so on every platform
// but a Linux box that happened to install one, NETWORK_IsGeoIPAvailable was false and every
// internet server in the browser drew "?" instead of a flag. MaxMind discontinued the legacy .dat
// format in 2019, so there was nothing to ship even if we had remembered to.
//
// The table lives as a lump inside zandronum.pk3 rather than as a file beside the exe. That is the
// whole point: a loose data file is precisely what a packaging step forgets, which is the bug this
// is fixing. Parsing is in geoiptable_compute.cpp, where the bounds checks are tested.
static TArray<BYTE>		g_FuaGeoBuffer;
static zx::GeoTable		g_FuaGeoTable;
static bool				g_bFuaGeoLoaded = false;

static void network_EnsureFuaGeoTable( void )
{
	if ( g_bFuaGeoLoaded )
		return;

	g_bFuaGeoLoaded = true;		// one attempt, whatever happens; a missing lump is not worth retrying

	const int lump = Wads.CheckNumForFullName( "fua_geoip.dat" );
	if ( lump < 0 )
		return;

	const int length = Wads.LumpLength( lump );
	if ( length <= 0 )
		return;

	g_FuaGeoBuffer.Resize( length );
	Wads.ReadLump( lump, &g_FuaGeoBuffer[0] );

	g_FuaGeoTable = zx::ParseGeoTable( &g_FuaGeoBuffer[0], static_cast<size_t>( length ));

	// Refusing the table means the lump is corrupt, so the memory is given back rather than held for
	// the rest of the session by something that will never be read.
	if ( g_FuaGeoTable.valid == false )
		g_FuaGeoBuffer.Clear( );
}

//*****************************************************************************
//
// [rc4l] Our table stores ISO alpha-2, and the rest of the engine speaks GeoIP's index. Walked once
// per lookup rather than cached: it runs when a server row is parsed, not per frame, and a 250-entry
// string compare is not worth a second table to keep in step.
static ULONG network_FuaCountryIndexFromAlpha2( const char *pszCode )
{
	if (( pszCode == NULL ) || ( pszCode[0] == '\0' ))
		return ( 0 );

	for ( ULONG ulIdx = 0; ulIdx < COUNTRYINDEX_LAN; ulIdx++ )
	{
		const char *pszCandidate = NETWORK_GetCountryCodeFromIndex( ulIdx, false );

		if (( pszCandidate != NULL ) && ( stricmp( pszCandidate, pszCode ) == 0 ))
			return ( ulIdx );
	}

	return ( 0 );
}

//*****************************************************************************
//
// [rc4l] Ask where an address is, without needing a server there to ask about.
//
// The browser draws the answer as twenty pixels of flag, which is not something you can check. This
// prints it, so "why is that server showing the wrong country" has an answer that does not require
// finding a server in that country first.
CCMD( fua_whereis )
{
	if ( argv.argc( ) < 2 )
	{
		Printf( "usage: fua_whereis <ip address>\n" );
		return;
	}

	NETADDRESS_s address;
	if ( address.LoadFromString( argv[1] ) == false )
	{
		Printf( "%s is not an address I can read.\n", argv[1] );
		return;
	}

	const ULONG ulIndex = NETWORK_GetCountryIndexFromAddress( address );

	if ( ulIndex == COUNTRYINDEX_LAN )
	{
		Printf( "%s is on a local network.\n", argv[1] );
		return;
	}

	if ( ulIndex == 0 )
	{
		Printf( "%s could not be placed. (GeoIP database: %s)\n", argv[1],
			NETWORK_IsGeoIPAvailable( ) ? "system" : "the table shipped in zandronum.pk3" );
		return;
	}

	Printf( "%s is in %s (%s / %s), via %s.\n", argv[1],
		NETWORK_GetCountryNameFromIndex( ulIndex ),
		NETWORK_GetCountryCodeFromIndex( ulIndex, false ),
		NETWORK_GetCountryCodeFromIndex( ulIndex, true ),
		NETWORK_IsGeoIPAvailable( ) ? "the system GeoIP database" : "the table in zandronum.pk3" );
}

//*****************************************************************************
//
ULONG NETWORK_GetCountryIndexFromAddress( NETADDRESS_s Address )
{
	// [rc4l] A v6 address is answered from our own table, because every lookup below is IPv4.
	//
	// abIP is zeroed while bIsIPv6 is set, so the v4 path would resolve 0.0.0.0 and draw whichever
	// flag sorts first -- a confident wrong country rather than none. The system database is not
	// consulted even where one exists: g_GeoIPDB is opened from GeoIP.dat, which is v4-only, and the
	// v6 ranges live in a separate GeoIPv6.dat that we never open. Asking it about a v6 address would
	// be asking the wrong file.
	if ( Address.bIsIPv6 )
	{
		// A v4-mapped address is a v4 address wearing a hat; it belongs on the v4 path, not in the
		// v6 half of the table, which has no ::ffff:0:0/96 ranges in it.
		if ( zx::IsV4MappedV6( Address.abIP6 ))
		{
			NETADDRESS_s Unmapped = Address;
			Unmapped.bIsIPv6 = false;
			zx::ExtractMappedV4( Address.abIP6, Unmapped.abIP );
			return NETWORK_GetCountryIndexFromAddress( Unmapped );
		}

		if ( zx::IsLocalV6( Address.abIP6 ))
			return COUNTRYINDEX_LAN;

		network_EnsureFuaGeoTable( );

		char v6code[3];
		if ( zx::GeoCodeForIndex( g_FuaGeoTable, zx::GeoLookupCodeIndexV6( g_FuaGeoTable, Address.abIP6 ), v6code ) == false )
			return 0;

		return network_FuaCountryIndexFromAlpha2( v6code );
	}

	const char *addressString = Address.ToStringNoPort();

	// [AK] IP addresses ranging between 172.16.0.0 to 172.31.255.255 are also
	// private and should be treated as LAN.
	if ((( Address.abIP[0] == 172 ) && ( Address.abIP[1] >= 16 ) && ( Address.abIP[1] <= 31 )) ||
		( strnicmp( "10.", addressString, 3 ) == 0 ) ||
		( strnicmp( "192.168.", addressString, 8 ) == 0 ) ||
		( strnicmp( "127.", addressString, 4 ) == 0 ))
	{
		return COUNTRYINDEX_LAN;
	}

	// A real GeoIP database wins when there is one: it is finer-grained than what we ship, and a
	// Linux box with the distribution package installed should keep using it.
	if ( NETWORK_IsGeoIPAvailable() )
		return GeoIP_id_by_addr ( g_GeoIPDB, addressString );

	network_EnsureFuaGeoTable( );

	// Big-endian on the wire, and the table is sorted by the same numeric order.
	const unsigned int ip = ( static_cast<unsigned int>( Address.abIP[0] ) << 24 )
		| ( static_cast<unsigned int>( Address.abIP[1] ) << 16 )
		| ( static_cast<unsigned int>( Address.abIP[2] ) << 8 )
		| static_cast<unsigned int>( Address.abIP[3] );

	char code[3];
	if ( zx::GeoCodeForIndex( g_FuaGeoTable, zx::GeoLookupCodeIndex( g_FuaGeoTable, ip ), code ) == false )
		return 0;

	return network_FuaCountryIndexFromAlpha2( code );
}

//*****************************************************************************
// [AK] Helper function to reduce code duplication.
const char *network_GetCountryStringFromIndex( ULONG ulIndex, const char *( *funcName )( int ))
{
	if ( ulIndex == COUNTRYINDEX_LAN )
		return "LAN";

	// [AK] Invalid indices (e.g. those greater than COUNTRYINDEX_LAN) should always return NULL.
	const char *pszString = funcName( ulIndex );
	return (( pszString == NULL ) || ( strlen( pszString ) == 0 )) ? "N/A" : pszString;
}

//*****************************************************************************
// [AK]
const char *NETWORK_GetCountryCodeFromIndex( ULONG ulIndex, bool bGetAlpha3 )
{
	return network_GetCountryStringFromIndex( ulIndex, bGetAlpha3 ? GeoIP_code3_by_id : GeoIP_code_by_id );
}

//*****************************************************************************
// [AK]
const char *NETWORK_GetCountryNameFromIndex( ULONG ulIndex )
{
	return network_GetCountryStringFromIndex( ulIndex, GeoIP_name_by_id );
}

//*****************************************************************************
//
const TArray<NetworkPWAD>& NETWORK_GetPWADList( void )
{
	network_TakePWADHashes( );
	return g_PWADs;
}

//*****************************************************************************
//
const TArray<NetworkPWAD>& NETWORK_GetAuthenticatedWADsList( void )
{
	network_TakePWADHashes( );
	return g_AuthenticatedWADs;
}

//*****************************************************************************
//
const char *NETWORK_GetIWAD( void )
{
	return g_IWAD.GetChars( );
}

//*****************************************************************************
//
// [rc4l] Bytes, or 0 when it could not be measured. See NetworkPWAD::size.
unsigned int NETWORK_GetIWADSize( void )
{
	return g_IWADSize;
}

//*****************************************************************************
//
void NETWORK_AddLumpForAuthentication( const LONG LumpNumber )
{
	if ( LumpNumber == -1 )
		return;

	// [AK] Check if we're trying to authenticate a duplicate lump.
	network_CheckIfDuplicateLump( LumpNumber );

	g_LumpNumsToAuthenticate.Push ( LumpNumber );
}

//*****************************************************************************
//
void NETWORK_GenerateLumpMD5Hash( const int LumpNum, FString &MD5Hash )
{
	const int lumpSize = Wads.LumpLength (LumpNum);
	BYTE *pbData = new BYTE[lumpSize];

	FWadLump lump = Wads.OpenLumpNum (LumpNum);

	// Dump the data from the lump into our data buffer.
	lump.Read (pbData, lumpSize);

	// Perform the checksum on our buffer, and free it.
	CMD5Checksum::GetMD5( pbData, lumpSize, MD5Hash );
	delete[] pbData;
}

//*****************************************************************************
//
// [Doruk-Aksoy] features/stock-extras -- hashes a lump of an autoloaded stock extra into that extra's own string, false for any other lump.
static bool network_HashStockExtraLump( const int LumpNum, std::vector<std::string> &ExtraChecksums )
{
	const int wadNum = Wads.GetParentWad( Wads.GetWadnumFromLumpnum( LumpNum ));
	if (( wadNum < 0 ) || !Wads.GetLoadedAutomatically( wadNum ))
		return false;
	const int extra = zx::stockextras::ComputeStockExtraIndex( Wads.GetWadFullName( wadNum ));
	if ( extra < 0 )
		return false;
	FString md5;
	NETWORK_GenerateLumpMD5Hash( LumpNum, md5 );
	ExtraChecksums[extra] += md5.GetChars( );
	return true;
}

//*****************************************************************************
//
bool NETWORK_IsAcceptedLumpChecksum( const char *Checksum )
{
	for ( unsigned int i = 0; i < g_lumpsAuthenticationAccepted.Size( ); i++ )
	{
		if ( g_lumpsAuthenticationAccepted[i].Compare( Checksum ) == 0 )
			return true;
	}
	return false;
}

//*****************************************************************************
//
bool network_GenerateLumpMD5HashAndWarnIfNeeded( const int LumpNum, const char *LumpName, FString &MD5Hash )
{
	NETWORK_GenerateLumpMD5Hash( LumpNum, MD5Hash );

	int wadNum = Wads.GetParentWad( Wads.GetWadnumFromLumpnum ( LumpNum ));

	// [BB] Check whether the containing file was loaded automatically.
	if ( ( wadNum >= 0 ) && Wads.GetLoadedAutomatically ( wadNum ) )
	{
		Printf ( PRINT_BOLD, "%s contains protected lump %s\n", Wads.GetWadFullName( wadNum ), LumpName );
		return false;
	}
	else
		return true;

}

//*****************************************************************************
//
void network_CheckIfDuplicateLump( const int LumpNum )
{
	const char *lumpName = Wads.GetLumpFullName( LumpNum );

	for ( unsigned int i = 0; i < DuplicateLumps.Size(); i++ )
	{
		// [AK] Check if the name of this lump matches that of any duplicate lumps on the list.
		// We'll also need to check if these lumps match the same file.
		if ( DuplicateLumps[i].CompareNoCase( lumpName ) == 0 )
		{
			FString fullPath = Wads.GetLumpFullPath( LumpNum );
			FString fileName = fullPath.Left( fullPath.Len() - strlen( lumpName ) - 1 );

			// [AK] If the lumps belong to the same file, print a message into the console and
			// remove it from the list.
			if ( DuplicateLumpFilenames[i].CompareNoCase( fileName ) == 0 )
			{
				Printf( TEXTCOLOR_YELLOW "%s contains duplicate protected lump %s\n", fileName.GetChars(), lumpName );
				g_bDuplicateLumpAuthenticated = true;

				DuplicateLumps.Delete( i );
				DuplicateLumpFilenames.Delete( i-- );
			}
		}
	}
}

//*****************************************************************************
//
void network_AddSpritesToList( std::set<AUTHENTICATELUMP_s> &list, const char *name, const std::set<char> frames, const LumpAuthenticationMode mode )
{
	char lumpName[9];

	if ( name == nullptr )
		return;

	// [AK] Search all of the loaded sprite lumps. Doing this isn't efficient,
	// but since this only happens during startup, it shouldn't be a problem.
	for ( int lump = 0; lump < Wads.GetNumLumps( ); lump++ )
	{
		if ( Wads.GetLumpNamespace( lump ) != ns_sprites )
			continue;

		Wads.GetLumpName( lumpName, lump );
		lumpName[sizeof( lumpName ) - 1] = 0;

		// [AK] Skip lumps that aren't using the sprite's name.
		if ( strnicmp( lumpName, name, 4 ) != 0 )
			continue;

		bool lumpIsValidSprite = false;

		// [AK] Verify that the lump uses the proper naming convention for sprites.
		// The frame and rotation (e.g. XXXXA1 or XXXXA2A8) must be valid.
		for ( unsigned int i = 4; i <= 6; i += 2 )
		{
			if ( static_cast<unsigned>( lumpName[i] - 'A' ) < MAX_SPRITE_FRAMES )
			{
				if ( R_IsCharUsuableAsSpriteRotation( lumpName[i + 1] ))
				{
					lumpIsValidSprite = true;
					break;
				}
			}
		}

		if ( lumpIsValidSprite == false )
			continue;

		// [AK] If only certain frames of the sprite should be authenticated,
		// check that the lump's name uses at least one the desired frames.
		if (( frames.size( ) > 0 ) && ( frames.find( lumpName[4] ) == frames.end( )) && ( frames.find( lumpName[6] ) == frames.end( )))
			continue;

		AUTHENTICATELUMP_s authenticatingLump = { lumpName, mode, ns_sprites };
		const auto result = list.insert( authenticatingLump );

		// [AK] If this lump is already on the list, just update the authentication
		// mode. Note that elements within a set are constant, so the mode can't
		// be updated directly. The existing entry must be removed first, and
		// the new entry added in afterward.
		if (( result.second == false ) && ( result.first->Mode != mode ))
		{
			list.erase( authenticatingLump );
			list.insert( authenticatingLump );
		}
	}
}

//*****************************************************************************
//
void network_ParseLumpAuthenticationMode( FScanner &sc, LumpAuthenticationMode &mode )
{
	sc.MustGetString( );

	if ( stricmp( sc.String, "last" ) == 0 )
		mode = LAST_LUMP;
	else if ( stricmp( sc.String, "all" ) == 0 )
		mode = ALL_LUMPS;
	else
		sc.ScriptError( "Unknown authentication mode \"%s\". It must be either \"last\" or \"all\".", sc.String );
}

//*****************************************************************************
// [Dusk] Gets a checksum of every map loaded.
FString NETWORK_MapCollectionChecksum( )
{
	FString longSum, fullSum;
	for( unsigned i = 0; i < wadlevelinfos.Size( ); i++ )
	{
		const char* mname = wadlevelinfos[i].MapName.GetChars();
		FString sum;

		// [BB] P_OpenMapData may throw an exception, so make sure that mname is a valid map.
		if ( P_CheckIfMapExists ( mname ) == false )
			continue;

		MapData* mdata = P_OpenMapData( mname, false );
		if ( !mdata )
			continue;

		BYTE BSum[16];
		mdata->GetChecksum( BSum );
		for (ULONG j = 0; j < sizeof( BSum ); j++)
			sum.AppendFormat ("%02X", BSum[j]);

		longSum += sum;
		delete mdata;
	}

	CMD5Checksum::GetMD5( reinterpret_cast<const BYTE *>( longSum.GetChars( ) ),
		longSum.Len( ), fullSum );
	return fullSum;
}

//*****************************************************************************
// [Dusk] Generates and stores the map collection checksum
void NETWORK_MakeMapCollectionChecksum( )
{
	if ( g_MapCollectionChecksum.IsEmpty( ) )
		g_MapCollectionChecksum = NETWORK_MapCollectionChecksum( );
}

//*****************************************************************************
// [TP]
static int STACK_ARGS namesort( const void* p1, const void* p2 )
{
	FName n1 = *reinterpret_cast<const FName*>( p1 );
	FName n2 = *reinterpret_cast<const FName*>( p2 );
	return stricmp( n1, n2 );
}

//*****************************************************************************
// [TP] Generates a name index of scripts for the below conversions. Done at map load.
void NETWORK_MakeScriptNameIndex()
{
	g_ACSNameIndex = FBehavior::StaticGetAllScriptNames();
	qsort( &g_ACSNameIndex[0], g_ACSNameIndex.Size(), sizeof g_ACSNameIndex[0], namesort );

	// Remove duplicates if there are any
	for ( unsigned int i = 1; i < g_ACSNameIndex.Size(); )
	{
		if ( g_ACSNameIndex[i - 1] == g_ACSNameIndex[i] )
			g_ACSNameIndex.Delete( i );
		else
			++i;
	}
}

//*****************************************************************************
// [TP] Converts a network representation of a script to a local script number.
int NETWORK_ACSScriptFromNetID( int netid )
{
	if ( netid < 0 )
	{
		unsigned idx = -netid - 2;
		if ( idx < g_ACSNameIndex.Size() )
		{
			return -g_ACSNameIndex[idx];
		}
		else
		{
			return 0;
		}
	}
	else
	{
		return netid;
	}
}

//*****************************************************************************
// [TP] Converts a script number to a network representation.
int NETWORK_ACSScriptToNetID( int script )
{
	if ( script < 0 )
	{
		FName name = FName ( ENamedName ( -script ));
		for ( int i = 0; i < (signed) g_ACSNameIndex.Size(); ++i )
		{
			if ( g_ACSNameIndex[i] == name )
			{
				return -i - 2;
			}
		}

		return NO_SCRIPT_NETID;
	}
	else
	{
		return script;
	}
}

//*****************************************************************************
//
FName NETWORK_ReadName( BYTESTREAM_s* bytestream )
{
	SDWORD index = bytestream->ReadShort();

	if ( index == -1 )
		return FName( bytestream->ReadString());
	else
		return FName( static_cast<ENamedName>( index ));
}

//*****************************************************************************
//
void NETWORK_WriteName( BYTESTREAM_s* bytestream, FName name )
{
	// Predefined names are the same on both the server and client in any case, so we can index those
	// with a short instead of a string. However, the ones that don't eat up 2 more bytes.
	// So, use this if most of the time the name is predefined.
	if ( name.IsPredefined() )
	{
		bytestream->WriteShort( name );
	}
	else
	{
		bytestream->WriteShort( -1 );
		bytestream->WriteString( name );
	}
}

//*****************************************************************************
// [TP]
void STACK_ARGS NETWORK_Printf( const char* format, ... )
{
	va_list argptr;
	va_start( argptr, format );

	if ( NETWORK_GetState() == NETSTATE_SERVER )
		SERVER_VPrintf( PRINT_HIGH, format, argptr, MAXPLAYERS );
	else
		VPrintf( PRINT_HIGH, format, argptr );

	va_end( argptr );
}

//*****************************************************************************
// [TP]
CCMD( dumpacsnetids )
{
	for ( int i = 0; i < (signed) g_ACSNameIndex.Size(); ++i )
	{
		FName name = g_ACSNameIndex[i];
		Printf( "%d: \"%s\" (%d)\n", -i - 2, name.GetChars(), name.GetIndex() );
	}
}

// [CW]
//*****************************************************************************
//
const char *NETWORK_GetClassNameFromIdentification( USHORT usActorNetworkIndex )
{
	if ( (usActorNetworkIndex == 0) || (usActorNetworkIndex > g_ActorNetworkIndexClassPointerMap.Size()) )
		return NULL;
	else
		return g_ActorNetworkIndexClassPointerMap[usActorNetworkIndex-1]->TypeName.GetChars( );
}

// [CW]
//*****************************************************************************
//
const PClass *NETWORK_GetClassFromIdentification( USHORT usActorNetworkIndex )
{
	if ( (usActorNetworkIndex == 0) || (usActorNetworkIndex > g_ActorNetworkIndexClassPointerMap.Size()) )
		return NULL;
	else
		return g_ActorNetworkIndexClassPointerMap[usActorNetworkIndex-1];
}

//*****************************************************************************
//
bool NETWORK_InClientMode( )
{
	return ( NETWORK_GetState( ) == NETSTATE_CLIENT ) || ( CLIENTDEMO_IsPlaying( ) == true );
}

//*****************************************************************************
//
bool NETWORK_IsConsolePlayerOrNotInClientMode( const player_t *pPlayer )
{
	// [BB] Not in client mode, so just return true.
	if ( NETWORK_InClientMode() == false )
		return true;

	// [BB] A null pointer is obviously not the console player.
	if ( pPlayer == NULL )
		return false;

	return ( pPlayer == &players[consoleplayer] );
}

//*****************************************************************************
//
bool NETWORK_IsConsolePlayer( const AActor *pActor )
{
	// [AK] The server can't ever be a consoleplayer, so return false.
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		return false;

	if ( ( pActor == NULL ) || ( pActor->player == NULL ) )
		return false;

	return ( pActor->player == &players[consoleplayer] );
}

//*****************************************************************************
//
bool NETWORK_IsConsolePlayerOrSpiedByConsolePlayerOrNotInClientMode( const player_t *pPlayer )
{
	if ( NETWORK_IsConsolePlayerOrNotInClientMode ( pPlayer ) )
		return true;

	return ( pPlayer && ( pPlayer->mo->CheckLocalView( consoleplayer ) ) );
}

//*****************************************************************************
//
bool NETWORK_IsActorClientHandled( const AActor *pActor )
{
	// [BB] Sanity check
	if ( pActor == NULL )
		return false;

	return ( ( pActor->NetworkFlags & NETFL_CLIENTSIDEONLY ) || ( pActor->NetID == 0 ) );
}

//*****************************************************************************
//
bool NETWORK_InClientModeAndActorNotClientHandled( const AActor *pActor )
{
	return ( NETWORK_InClientMode() && ( NETWORK_IsActorClientHandled ( pActor ) == false ) );
}

//*****************************************************************************
//
bool NETWORK_IsClientPredictedSpecial( const int Special )
{
	return ( ( Special == ThrustThing ) || ( Special == ThrustThingZ ) );
}

//*****************************************************************************
//
SDWORD NETWORK_Check ( ticcmd_t *pCmd )
{
	FString string;
	string.AppendFormat ( "%d%d%d", pCmd->ucmd.pitch, pCmd->ucmd.yaw, pCmd->ucmd.roll );
	FString hash;
	CMD5Checksum::GetMD5( reinterpret_cast<const BYTE*>(string.GetChars()), string.Len(), hash );

	return hash[2] + ( hash[0] << 8 ) + ( hash[5] << 16 ) + ( hash[7] << 24 );
}

//*****************************************************************************
//
int NETWORK_AttenuationFloatToInt ( const float fAttenuation )
{
	if ( fAttenuation == ATTN_NONE )
		return ATTN_INT_NONE;
	else if ( fAttenuation == ATTN_NORM )
		return ATTN_INT_NORM;
	else if ( fAttenuation == ATTN_IDLE )
		return ATTN_INT_IDLE;
	else if ( fAttenuation == ATTN_STATIC )
		return ATTN_INT_STATIC;
	else if ( fAttenuation > 0.f )
		return ATTN_INT_COUNT + clamp<int>( static_cast<int> ( fAttenuation * 25.f ), 0, 255 - ATTN_INT_COUNT );
	else {
		Printf( "NETWORK_AttenuationFloatToInt: Negative attenuation value: %f\n", fAttenuation );
		return 255; // Don't let the clients hear it, it could be dangerous.
	}
}

//*****************************************************************************
//
float NETWORK_AttenuationIntToFloat ( const int iAttenuation )
{
	switch (iAttenuation)
	{
	case ATTN_INT_NONE:
		return ATTN_NONE;

	case ATTN_INT_NORM:
		return ATTN_NORM;

	case ATTN_INT_IDLE:
		return ATTN_IDLE;

	case ATTN_INT_STATIC:
		return ATTN_STATIC;
	default:
		break;
	}
	return float( iAttenuation - ATTN_INT_COUNT ) / 25.f;
}

//*****************************************************************************
//*****************************************************************************
//
LONG NETWORK_GetState( void )
{
	return ( g_lNetworkState );
}

//*****************************************************************************
//
void NETWORK_SetState( LONG lState )
{
	if ( lState >= NUM_NETSTATES || lState < 0 )
		return;

	// [BB] A client may have renamed itself while being disconnected in full console mode.
	if ( ( gamestate == GS_FULLCONSOLE ) && ( lState == NETSTATE_CLIENT ) && ( g_lNetworkState != NETSTATE_CLIENT ) )
		D_SetupUserInfo();

	g_lNetworkState = lState;

	// [BB] Limit certain CVARs like turbo on clients. Needs to be done here in addition
	// to where the CVAR is implemented, because the check over there is not
	// applied when the network state changes.
	if ( g_lNetworkState == NETSTATE_CLIENT )
	{
		CLIENT_LimitProtectedCVARs();
	}

	// [rc4l] Becoming a client closes the dev-mode gate until the server allows cheats; leaving opens it.
	zx::devmode::Refresh();

	// Alert the status bar that multiplayer status has changed.
	if (( g_lNetworkState != NETSTATE_SERVER ) &&
		( StatusBar ) &&
		( screen ))
	{
		StatusBar->MultiplayerChanged( );
	}
}

//*****************************************************************************
//*****************************************************************************
//
//*****************************************************************************
// [RC]
// [rc4l] Size of a file on disk, for NetworkPWAD::size. 0 when it cannot be measured -- which is how
// "unknown" is spelled on the wire too, so an unreadable file degrades to the same thing an older
// server sends rather than to a wrong number.
//
// Clamped to 32 bits because that is the width of the SQF2_FUA_WAD_SIZES field. A PWAD over 4 GB is
// not something a launcher query is going to describe usefully, and reporting its low bits would be
// worse than reporting the ceiling.
static unsigned int network_FileSize( const char *pszPath )
{
	if ( pszPath == NULL )
		return 0;

	FILE *pFile = fopen( pszPath, "rb" );
	if ( pFile == NULL )
		return 0;

	const int lLength = Q_filelength( pFile );
	fclose( pFile );

	if ( lLength <= 0 )
		return 0;

	return static_cast<unsigned int>( lLength );
}

//*****************************************************************************
//
static void network_InitPWADList( void )
{
	ZX_ZONE("load/startup_wad_hashes");   // [Doruk-Aksoy] Every loaded file listed and its hash started.
	// [Doruk-Aksoy] A rebuild first takes the last build's hashes, so no thread is left reading the old files.
	network_TakePWADHashes( );
	std::vector<int> hashWads;
	std::vector<std::string> hashPaths;
	g_PWADs.Clear();

	// [rc4l] PROVENANCE: NO UPSTREAM COMMIT -- ours.
	//   SUPERSEDED BY: nothing. Upstream builds this list once per process because upstream has no
	//   way to change the loaded files without exiting; wad_reload does, so the second build is a
	//   case that cannot arise there.
	//   ON PORT: keep.
	//
	// The authenticated list was cleared with the PWAD list above and this line was simply absent, so
	// every rebuild appended to whatever was already in it. Nothing noticed while a process loaded
	// its files once and never again -- which was true of this engine until wad_reload.
	//
	// It stopped being true the moment a client could reload onto a server's file set. Hosting an
	// experience does exactly that: boot on the IWAD, reload onto the entry, connect. The list then
	// held the first boot's files AND the second's, so the client offered six where it had loaded
	// four, the server matched five of them, and the join was refused for protected-lump
	// authentication -- naming a file both sides had, as missing.
	g_AuthenticatedWADs.Clear();

	// Find the IWAD index.
	ULONG ulNumPWADs = 0, ulRealIWADIdx = 0;
	for ( ULONG ulIdx = 0; Wads.GetWadName( ulIdx ) != NULL; ulIdx++ )
	{
		if ( Wads.GetLoadedAutomatically( ulIdx ) == false ) // Since WADs can now be loaded within pk3 files, we have to skip over all the ones automatically loaded. To my knowledge, the only way to do this is to skip wads that have a colon in them.
		{
			if ( ulNumPWADs == FWadCollection::IWAD_FILENUM )
			{
				ulRealIWADIdx = ulIdx;
				break;
			}

			ulNumPWADs++;
		}
	}

	g_IWAD = Wads.GetWadName( ulRealIWADIdx );
	g_IWADSize = network_FileSize( Wads.GetWadFullName( ulRealIWADIdx ));

	// Collect all the PWADs into a list.
	for ( ULONG ulIdx = 0; Wads.GetWadName( ulIdx ) != NULL; ulIdx++ )
	{
		// [SB] Skip nested WADs, they can't be checksummed and only their parents matter anyway. 
		if ( Wads.GetParentWad( ulIdx ) != static_cast<int>( ulIdx ))
		{
			continue;
		}

		const bool bIsIwad = ( ulIdx == ulRealIWADIdx );
		const bool bIsBaseWad = ( stricmp( Wads.GetWadName( ulIdx ), BASEWAD ) == 0 ); // [SB] Corrected to use BASEWAD instead of GAMENAMELOWERCASE ".pk3"

		// [Doruk-Aksoy] The checksum is left empty here and written in by network_TakePWADHashes before any reader sees the list.
		NetworkPWAD pwad;
		pwad.name = Wads.GetWadName( ulIdx );
		pwad.wadnum = ulIdx;
		pwad.size = network_FileSize( Wads.GetWadFullName( ulIdx ));

		// Skip the IWAD, zandronum.pk3, files that were automatically loaded from subdirectories (such as skin files), and WADs loaded automatically within pk3 files.
		// [BB] The latter are marked as being loaded automatically.
		const bool bListed = !bIsIwad && !bIsBaseWad && !Wads.GetLoadedAutomatically( ulIdx );
		if ( bListed )
		{
			g_PWADs.Push( pwad );
		}

		// [SB] Only add files that contain protected lumps or levels.
		const bool bAuthenticated = Wads.WadContainsAuthenticatedLumps( ulIdx );
		if ( bAuthenticated )
		{
			g_AuthenticatedWADs.Push( pwad );
		}

		if ( bListed || bAuthenticated )
		{
			hashWads.push_back( ulIdx );
			hashPaths.push_back( Wads.GetWadFullName( ulIdx ));
		}
	}

	// [Doruk-Aksoy] Each file hashed from its bytes on disk on a thread of its own, as reading a mod's hundreds of megabytes held the startup for a second; nothing is remembered between launches, so a checksum is always the file's own.
	const auto md5 = []( const std::string &path ) { char hex[33]; return zx::Md5OfFile( path.c_str( ), hex, sizeof( hex )) ? std::string( hex ) : std::string( ); };
	std::lock_guard<std::mutex> lock( g_PWADHashesLock );
	g_PWADHashWads = hashWads;
	g_PWADHashPaths = hashPaths;
	if ( zx::mainloop::Stepped( ))
	{
		// [Doruk-Aksoy] A stepped loop's main thread (a browser's) may not wait on another, so there the files are hashed here.
		for ( const std::string &path : hashPaths )
		{
			std::promise<std::string> done;
			done.set_value( md5( path ));
			g_PWADHashes.push_back( done.get_future( ));
		}
	}
	else
	{
		g_PWADHashes = zx::ComputeInBackground( hashPaths, md5 );
	}
}

//*****************************************************************************
//
// [Doruk-Aksoy] Waits for the loaded files' hashes still being worked out and writes each into both lists, so a reader never sees a list without its checksums.
static void network_TakePWADHashes( void )
{
	std::lock_guard<std::mutex> lock( g_PWADHashesLock );
	if ( g_PWADHashes.empty( ))
		return;

	ZX_ZONE( "load/wad_hash_wait" );   // [Doruk-Aksoy] a reader waiting for the hashes
	const std::vector<std::string> sums = zx::ComputeTakeResults( g_PWADHashes );
	for ( size_t i = 0; i < sums.size( ); i++ )
	{
		if ( sums[i].empty( ))
			Printf( "%s: could not be read for its checksum\n", g_PWADHashPaths[i].c_str( ));
		for ( unsigned j = 0; j < g_PWADs.Size( ); j++ )
			if ( g_PWADs[j].wadnum == g_PWADHashWads[i] ) g_PWADs[j].checksum = sums[i].c_str( );
		for ( unsigned j = 0; j < g_AuthenticatedWADs.Size( ); j++ )
			if ( g_AuthenticatedWADs[j].wadnum == g_PWADHashWads[i] ) g_AuthenticatedWADs[j].checksum = sums[i].c_str( );
	}
	g_PWADHashWads.clear( );
	g_PWADHashPaths.clear( );
}

void network_Error( const char *pszError )
{
	Printf( TEXTCOLOR_GREEN "%s\n", pszError );
}

//*****************************************************************************
//
// [rc4l] A socket that hears v6 AND v4, or a plain v4 one where the first is not available.
//
// ONE socket rather than two. Turning IPV6_V6ONLY off makes a v6 socket accept v4 peers as well,
// delivered as ::ffff:a.b.c.d, which NETADDRESS_s::LoadFromSocketAddress puts straight back into v4
// so nothing downstream ever sees the mapped form. Two listeners would have meant two read loops and
// a new question, which socket did that arrive on, for no gain.
//
// The fallback is not defensive padding. IPV6_V6ONLY defaults on in some places and off in others, a
// host can have the v6 stack disabled outright, and a socket that exists but will only ever hear v6
// would make us invisible to every v4 player. If any part of that fails we close it and open exactly
// the socket we always opened.
// [rc4l] Reports what it got instead of writing the global itself.
//
// Two sockets are allocated and they do not have to agree: the LAN one asks for v4 outright, and
// either can fall back on a machine with v6 switched off. While this assigned the global directly,
// whichever socket was allocated LAST decided how EVERY packet was addressed, so a v4 LAN socket
// silently told the main socket to stop mapping and the reverse broke LAN discovery just as quietly.
static SOCKET network_AllocateSocket( bool bWantDualStack, bool &bGotDualStack )
{
	SOCKET	Socket;

	bGotDualStack = false;

	if ( bWantDualStack )
	{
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
	}

	// Allocate a socket.
	Socket = socket( PF_INET, SOCK_DGRAM, IPPROTO_UDP );
	if ( Socket == INVALID_SOCKET )
	{
		static char network_AllocateSocket[] = "network_AllocateSocket: Couldn't create socket!";
		network_Error( network_AllocateSocket );
	}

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
	// broadcast at all, and harmless: the call simply fails there, and LAN discovery keeps its own
	// separate socket either way.
	setsockopt( Socket, SOL_SOCKET, SO_BROADCAST, (const char *)&enable, sizeof( enable ));
	if ( bReUse )
		setsockopt( Socket, SOL_SOCKET, SO_REUSEADDR, (const char *)&enable, sizeof( enable ));

	// [rc4l] The bind has to match the SOCKET'S family rather than the caller's expectations. A
	// dual-stack socket binds in6addr_any, which covers every v4 address too; handing it a
	// sockaddr_in fails outright and the server never comes up at all.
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
/*
    struct timeval   timeout;
    fd_set           fdset;

    FD_ZERO(&fdset);
    FD_SET(g_NetworkSocket, &fdset);
    timeout.tv_sec = 0;
    timeout.tv_usec = 1000000 / TICRATE;
    if (select (static_cast<int>(g_NetworkSocket)+1, &fdset, NULL, NULL, &timeout) == -1)
        return;
*/
#else
    struct timeval   timeout;
    fd_set           fdset;

    FD_ZERO(&fdset);
    if (do_stdin)
    	FD_SET(0, &fdset);

    FD_SET(g_NetworkSocket, &fdset);
    timeout.tv_sec = 0;
    timeout.tv_usec = 1000000 / TICRATE;
    if (select (static_cast<int>(g_NetworkSocket)+1, &fdset, NULL, NULL, &timeout) == -1)
        return;

    stdin_ready = FD_ISSET(0, &fdset);
#endif
} 

//*****************************************************************************
// [BB] Let Skulltag's existing code use ZDoom's MD5 code.
void CMD5Checksum::GetMD5(const BYTE* pBuf, UINT nLength, FString &OutString)
{
	MD5Context md5;
	BYTE readbuf[16];
	char MD5SumFull[33];
	char *MD5Sum = MD5SumFull;
	md5.Update(pBuf, nLength);
	md5.Final(readbuf);
	for(int j = 0; j < 16; ++j)
	{
		mysnprintf(MD5Sum, sizeof(MD5Sum), "%02x", readbuf[j]);
		++++MD5Sum;
	}
	*MD5Sum = 0;
	OutString = MD5SumFull;
}

//*****************************************************************************
//
BufferParameter &BufferParameter::operator() ( BYTESTREAM_s *byteStream )
{
	DeleteData( );

	if ( byteStream != nullptr )
	{
		size = byteStream->ReadShort( );
		data = new unsigned char[size];
		byteStream->ReadBuffer( data, size );
	}

	return *this;
}

//*****************************************************************************
//
BufferParameter &BufferParameter::operator= ( const BufferParameter &other )
{
	if ( this != &other )
		CopyData( other.data, other.size );

	return *this;
}

//*****************************************************************************
//
void BufferParameter::DeleteData( void )
{
	if ( data != nullptr )
	{
		delete[] data;
		data = nullptr;
		size = 0;
	}
}

//*****************************************************************************
//
void BufferParameter::CopyData( unsigned char *newData, unsigned short newSize )
{
	DeleteData( );

	if (( newData != nullptr ) && ( newSize > 0 ))
	{
		data = new unsigned char[newSize];
		size = newSize;
		memcpy( data, newData, newSize );
	}
}

//*****************************************************************************
//	CONSOLE COMMANDS

CCMD( ip )
{
	NETADDRESS_s	LocalAddress;

	// The network module isn't initialized in these cases.
	if (( NETWORK_GetState( ) != NETSTATE_SERVER ) &&
		( NETWORK_GetState( ) != NETSTATE_CLIENT ))
	{
		return;
	}

	LocalAddress = NETWORK_GetLocalAddress( );

	Printf( PRINT_HIGH, "IP address is %s\n", LocalAddress.ToString() );
}

//*****************************************************************************
//
CCMD( netstate )
{
	switch ( g_lNetworkState )
	{
	case NETSTATE_SINGLE:

		Printf( "Game being run as in SINGLE PLAYER.\n" );
		break;
	case NETSTATE_SINGLE_MULTIPLAYER:

		Printf( "Game being run as in MULTIPLAYER EMULATION.\n" );
		break;
	case NETSTATE_CLIENT:

		Printf( "Game being run as a CLIENT.\n" );
		break;
	case NETSTATE_SERVER:

		Printf( "Game being run as a SERVER.\n" );
		break;
	}
}

//*****************************************************************************
//
#if BUILD_ID != BUILD_RELEASE
CCMD( dumpnetclassids )
{
	for ( unsigned int i = 0; i < g_ActorNetworkIndexClassPointerMap.Size(); ++i )
		Printf ( "%d - %s\n", i, g_ActorNetworkIndexClassPointerMap[i]->TypeName.GetChars() );
}
#endif

#ifdef	_DEBUG
// DEBUG FUNCTION!
void NETWORK_FillBufferWithShit( BYTESTREAM_s *pByteStream, ULONG ulSize )
{
	ULONG	ulIdx;

	for ( ulIdx = 0; ulIdx < ulSize; ulIdx++ )
		pByteStream->WriteByte( M_Random( ));

//	g_NetworkMessage.Clear();
}

CCMD( fillbufferwithshit )
{
	// Fill the packet with 1k of SHIT!
	NETWORK_FillBufferWithShit( &g_NetworkMessage.ByteStream, 1024 );
}

CCMD( testnetstring )
{
	if ( argv.argc( ) < 2 )
		return;

//	Printf( "%s: %d", argv[1], gethostbyname( argv[1] ));
	Printf( "%s: %d\n", argv[1], inet_addr( argv[1] ));
	if ( inet_addr( argv[1] ) == INADDR_NONE )
		Printf( "FAIL!\n" );
}
#endif	// _DEBUG
