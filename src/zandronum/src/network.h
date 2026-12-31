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
// Filename: network.h
//
// Description: Contains network definitions and functions not specifically
// related to the server or client.
//
//-----------------------------------------------------------------------------

#ifndef __NETWORK_H__
#define __NETWORK_H__

#include "c_cvars.h"
#include "d_player.h"
#include "i_net.h"
#include "p_setup.h"
#include "sv_main.h"
#include "tflags.h"

//*****************************************************************************
//	DEFINES

// Movement stuff.
enum
{
	CM_X			= 1 << 0,
	CM_Y			= 1 << 1,
	CM_Z			= 1 << 2,
	CM_ANGLE		= 1 << 3,
	CM_VELX			= 1 << 4,
	CM_VELY			= 1 << 5,
	CM_VELZ			= 1 << 6,
	CM_PITCH		= 1 << 7,
	CM_MOVEDIR		= 1 << 8,
	CM_REUSE_X		= 1 << 9,
	CM_REUSE_Y		= 1 << 10,
	CM_REUSE_Z		= 1 << 11,
	CM_LAST_X		= 1 << 12,
	CM_LAST_Y		= 1 << 13,
	CM_LAST_Z		= 1 << 14,
	CM_NOLAST		= 1 << 15, // [WS] We do not have enough room for more flags here.
};

// [BB] Flags for client_MovePlayer/SERVERCOMMANDS_MovePlayer
enum
{
	PLAYER_VISIBLE		= 1 << 0,
	PLAYER_ATTACK		= 1 << 1,
	PLAYER_ALTATTACK	= 1 << 2,
	PLAYER_CROUCHING	= 1 << 3,
	PLAYER_SENDVELX		= 1 << 4,
	PLAYER_SENDVELY		= 1 << 5,
	PLAYER_SENDVELZ		= 1 << 6,
	PLAYER_ONLIFT		= 1 << 7,
};

/* [BB] This is not used anywhere anymore.
// Should we use huffman compression?
#define	USE_HUFFMAN_COMPRESSION

// Extra player update info for spectators.
#define	PLAYER_UPDATE_WEAPON	1
#define	PLAYER_UPDATE_PITCH		2
*/

// Movement flags being sent by the client.
#define	CLIENT_UPDATE_YAW				0x01
#define	CLIENT_UPDATE_PITCH				0x02
#define	CLIENT_UPDATE_ROLL				0x04
#define	CLIENT_UPDATE_BUTTONS			0x08
#define	CLIENT_UPDATE_FORWARDMOVE		0x10
#define	CLIENT_UPDATE_SIDEMOVE			0x20
#define	CLIENT_UPDATE_UPMOVE			0x40
#define	CLIENT_UPDATE_BUTTONS_LONG		0x80

// [BC/BB] Flags to handle jumps in code pointers
enum ClientJumpUpdateFlag
{
	CLIENTUPDATE_FRAME			= 1,
	CLIENTUPDATE_POSITION		= 2,
	CLIENTUPDATE_SKIPPLAYER		= 4
};

typedef TFlags<ClientJumpUpdateFlag, unsigned int> ClientJumpUpdateFlags;
DEFINE_TFLAGS_OPERATORS (ClientJumpUpdateFlags)

// Identifying states (the cheap & easy way out)
enum NetworkActorState
{
	STATE_SPAWN = 1,
	STATE_SEE,
	STATE_PAIN,
	STATE_MELEE,
	STATE_MISSILE,
	STATE_DEATH,
	STATE_XDEATH,
	STATE_RAISE,
	STATE_HEAL,
	STATE_CRASH,
	STATE_IDLE,
	STATE_WOUND, // [Dusk]
	STATE_ARCHVILE_HEAL, // [EP]
};

// Identifying player states (again, cheap & easy)
enum PLAYERSTATE_e
{
	STATE_PLAYER_IDLE,
	STATE_PLAYER_SEE,
	STATE_PLAYER_ATTACK,
	STATE_PLAYER_ATTACK2,
	STATE_PLAYER_ATTACK_ALTFIRE,
};

// [AK] HUD message types and flags.
#define	HUDMESSAGETYPE_NORMAL			0
#define	HUDMESSAGETYPE_FADEOUT			1
#define	HUDMESSAGETYPE_TYPEONFADEOUT	2
#define	HUDMESSAGETYPE_FADEINOUT		3

#define HUDMESSAGETYPE_MASK				0x00000003
// Was this a HUD message created using ACS?
#define HUDMESSAGE_ACS					0x00000004
// Should we send the HUD width and height?
#define HUDMESSAGE_SEND_HUDSIZE			0x00000008
// Should we send the clipping rectangle?
#define HUDMESSAGE_SEND_CLIPRECT		0x00000010
// Should we send the wrap width?
#define HUDMESSAGE_SEND_WRAPWIDTH		0x00000020
// Should we send the name of the font used?
#define HUDMESSAGE_SEND_FONT			0x00000040

// [AK] These are redefines of some the ACS HUD message flags. This is so all the flags
// can be stored into a single short instead of sending a long.
#define HUDMESSAGE_NET_ALPHA			0x00000080
#define HUDMESSAGE_NET_NOWRAP			0x00000100
#define HUDMESSAGE_NET_LOG				0x00000200
#define HUDMESSAGE_NET_ADDBLEND			0x00000400

// [AK] These are redefines of the ACS HUD message layer and visibility flags. This way,
// everything can fit into a single short instead of sending a long.
// Note that only two layer flags are sent, not three. This is because HUDMSG_LAYER_OVERHUD
// is default and standard behaviour, and doesn't do anything, so we don't need to send it.
#define HUDMESSAGE_NET_LAYERSHIFT		11
#define HUDMESSAGE_NET_LAYERMASK		0x00001800
#define HUDMESSAGE_NET_VISIBLESHIFT		13
#define HUDMESSAGE_NET_VISIBLEMASK		0x0000E000

// Different levels of network messages.
#define	NETMSG_LITE		0
#define	NETMSG_MEDIUM	1
#define	NETMSG_HIGH		2

// Which actor flags are being updated?
enum FlagSet
{
	FLAGSET_UNKNOWN,
	FLAGSET_FLAGS,
	FLAGSET_FLAGS2,
	FLAGSET_FLAGS3,
	FLAGSET_FLAGS4,
	FLAGSET_FLAGS5,
	FLAGSET_FLAGS6,
	FLAGSET_FLAGS7,
	FLAGSET_FLAGSST,
	// [MGOOOOOO] Appended, never inserted: this enum is sent as a Byte by SetThingFlags, so
	// renumbering an existing entry would break protocol compatibility. flags8 (MBF21) had no
	// entry at all until now, which meant A_ChangeFlag on an MF8_* flag never reached clients.
	FLAGSET_FLAGS8,
	FLAGSET_FLAGS9,
	// [rc4l] Appended for the same reason as flags8/flags9 above: this enum goes out as a Byte, so a
	// new entry may only ever go on the end. mvFlags is authored from DECORATE and only changes at
	// runtime if a mod calls A_ChangeFlag/SetActorProperty on one, so this costs nothing in practice.
	FLAGSET_MVFLAGS,
	// [Doruk-Aksoy] ZandroX's own fua_flags word, appended for the same reason.
	FLAGSET_FUAFLAGS,
	// [Doruk-Aksoy] renderflags and BounceFlags, which A_ChangeFlag changed on the server alone until now.
	FLAGSET_RENDERFLAGS,
	FLAGSET_BOUNCEFLAGS,
	// [Doruk-Aksoy] UZDoom's second render word.
	FLAGSET_RENDERFLAGS2
};

enum ActorScaleFlag
{
	ACTORSCALE_X = 1,
	ACTORSCALE_Y = 2
};

// [rc4l] Which sprite-orientation fields a SetThingSpriteOrientation command carries.
//
// This is deliberately NOT a new CM_ bit on MoveThing: those flags are a full 16 bits (CM_NOLAST is
// 1<<15) and widening them would cost two bytes on every position update in the game, forever, to
// carry values a script sets once in a while. A byte of flags here leaves room for the rest of the
// sprite-orientation group -- SpriteAngle and SpriteRotation -- to arrive without another command.
enum SpriteOrientationFlag
{
	SPRITEORIENT_ROLL = 1,
	SPRITEORIENT_OFFSET = 2,	// [Doruk-Aksoy] A_SpriteOffset's shift
	SPRITEORIENT_SPRITEANGLES = 4,	// [Doruk-Aksoy] SpriteAngle and SpriteRotation
	SPRITEORIENT_VISIBLEROTATION = 8,	// [Doruk-Aksoy] VisibleAngles and VisiblePitch
};

// [ZandroX] Which dimensions a SetThingSize command carries.
enum ActorSizeFlag
{
	ACTORSIZE_RADIUS = 1,
	ACTORSIZE_HEIGHT = 2,
	// [MGOOOOOO] The attack extent (HitRadius / HitHeight) is server-authoritative and normally not
	// replicated at all. These two bits are set only while sv_debugexplosions + sv_cheats are on,
	// so the client-side hitbox overlay can draw a truthful attack box; ordinary play never sets
	// them and the wire format is unchanged for every existing sender.
	ACTORSIZE_HITRADIUS = 4,
	ACTORSIZE_HITHEIGHT = 8,
	ACTORSIZE_HITSIDES = 16	// [MGOOOOOO] features/hitshape: the attack hitbox's side count, debug-only like the two above
};

enum SetPlayerStatusFlag
{
	SETPLAYERSTATUS_CLIENTSENDSUPDATE		= 1 << 0,
	SETPLAYERSTATUS_SERVERCANTSENDUPDATE	= 1 << 1,
};

// [Doruk-Aksoy] The kinds of translation range sent to clients are features/trnslate's TranslationRangeKind now.

// [AK] If we're updating the map rotation then what exactly are we doing?
enum UpdateMapRotationType
{
	UPDATE_MAPROTATION_ADDMAP,
	UPDATE_MAPROTATION_DELMAP,
	UPDATE_MAPROTATION_CLEAR,
	UPDATE_MAPROTATION_RESET,
	UPDATE_MAPROTATION_SETNEXTPOSITION,
	// [rc4l] Ported from zandronum@f522876fe386925f508425afceb41474914d4c24: an entry's used status, after the last as theirs.
	UPDATE_MAPROTATION_SETUSEDSTATUS,
};

// [AK] What kind of team score are we sending to clients?
enum TeamScoreType
{
	TEAMSCORE_FRAGS,
	TEAMSCORE_POINTS,
	TEAMSCORE_WINS,
};

// Which actor sound is being updated?
#define	ACTORSOUND_SEESOUND			1
#define	ACTORSOUND_ATTACKSOUND		2
#define	ACTORSOUND_PAINSOUND		3
#define	ACTORSOUND_DEATHSOUND		4
#define	ACTORSOUND_ACTIVESOUND		5

// [BB]: Some optimization. For some actors that are sent in bunches, to reduce the size,
// just send some key letter that identifies the actor, instead of the full name.
#define NUMBER_OF_ACTOR_NAME_KEY_LETTERS	3
#define NUMBER_OF_WEAPON_NAME_KEY_LETTERS	10

// [AK] The country index that indicates a LAN connection.
#define COUNTRYINDEX_LAN	UCHAR_MAX


// [BB] 5 = 1 + 4 (SVC_HEADER + packet number)
const int PACKET_HEADER_SIZE = 5;

//*****************************************************************************
enum
{
	// Program is being run in single player mode.
	NETSTATE_SINGLE,

	// Program is being run in single player mode, emulating a network game (bots, etc).
	NETSTATE_SINGLE_MULTIPLAYER,

	// Program is a client playing a network game.
	NETSTATE_CLIENT,

	// Program is a server, hosting a game.
	NETSTATE_SERVER,

	NUM_NETSTATES
};

//*****************************************************************************
//	CLASSES

// [BB] Legacy interface that redirects all calls to Skulltag's old MD5 code to the ZDoom MD5 code.
class CMD5Checksum
{
public:
	static void GetMD5( const BYTE *pBuf, UINT nLength, FString &OutString );
};

//*****************************************************************************
//	STRUCTURES

// [AK] Buffer parameter type used by the network protocol.
struct BufferParameter
{
public:
	unsigned char *data;
	unsigned short size;

	BufferParameter( void ) : data( nullptr ), size( 0 ) { }
	BufferParameter( unsigned char *_data, unsigned short _size ) : BufferParameter( ) { CopyData( _data, _size ); }
	BufferParameter( const BufferParameter &other ) : BufferParameter( other.data, other.size ) { }
	~BufferParameter( void ) { DeleteData( ); }

	BufferParameter &operator() ( BYTESTREAM_s *byteStream );
	BufferParameter &operator= ( const BufferParameter &other );

private:
	void DeleteData( void );
	void CopyData( unsigned char *newData, unsigned short newSize );
};

//*****************************************************************************
// [TP] Now a struct
struct NetworkPWAD
{
	FString name;
	FString checksum;
	int wadnum; // [TP] Added wadnum

	// [rc4l] Size on disk in bytes, for SQF2_FUA_WAD_SIZES; 0 when it could not be measured.
	//
	// Recorded HERE, when the list is built, rather than measured when a launcher asks: the list is
	// rebuilt once per wad set, and this loop already reads every one of these files end to end to
	// checksum it. Measuring at query time would instead put a stat per PWAD on the path that answers
	// every launcher in the world, several times a minute.
	unsigned int size;

	NetworkPWAD( ) : wadnum( 0 ), size( 0 ) { }
};

//*****************************************************************************
//	VARIABLES

// [rc4l] Size of the loaded IWAD in bytes, for SQF2_FUA_WAD_SIZES. 0 when it could not be measured.
unsigned int	NETWORK_GetIWADSize( void );

extern FString g_lumpsAuthenticationChecksum;
// [Doruk-Aksoy] features/stock-extras -- the protected lumps without the stock extras, which demos record and check.
extern FString g_lumpsAuthenticationMainChecksum;
extern FString g_MapCollectionChecksum;

//*****************************************************************************
//	PROTOTYPES

void			NETWORK_Construct( USHORT usPort, bool bAllocateLANSocket );
void			NETWORK_Destruct( void );

int				NETWORK_GetPackets( void );
// [Doruk-Aksoy] A client with a tic in flight: every datagram waiting set aside unparsed with its arrival, for NETWORK_GetPackets to return first.
void			NETWORK_DeferPackets( void );
// [Doruk-Aksoy] Drops what was set aside, which a connection that ended never reads.
void			NETWORK_ForgetDeferredPackets( void );
int				NETWORK_GetLANPackets( void );
NETADDRESS_s	NETWORK_GetFromAddress( void );
// [KI] Ported from zandronum@32ff6e13bd13b4c843ef76e9ed1974a214154935: bUseZStd picks zstd for the game paths that pass true.
// [KI] bUseZStd defaults to false, which 3.3 has no default for, so a caller that omits it gets the always-readable encoding and stays right whatever that encoding becomes.
void			NETWORK_LaunchPacket( NETBUFFER_s *buffer, NETADDRESS_s address, bool bUseZStd = false );

// [rc4l] Broadcast onto the LAN via the dedicated send-only v4 socket (see network.cpp).
void			NETWORK_LaunchBroadcast( NETBUFFER_s *pBuffer, NETADDRESS_s Address );

// [rc4l] Whether a dedicated LAN broadcast socket exists (a dual-stack server); if not, the plain v4
// game socket can broadcast itself and callers should use NETWORK_LaunchPacket.
bool			NETWORK_CanBroadcastOnLAN( void );

// [rc4l] Patch the port of the last received-from address; used by the LAN pump to restore the game
// port that a broadcast's ephemeral source port cannot carry.
void			NETWORK_OverrideFromAddressPort( USHORT usPort );
NETADDRESS_s	NETWORK_GetLocalAddress( void );
NETADDRESS_s	NETWORK_GetCachedLocalAddress( void );
NETBUFFER_s		*NETWORK_GetNetworkMessageBuffer( void );
// [KI] Ported from zandronum@65c18dca9d3cd2a2f9624dc90daa56991ecac303: the loaded zstddict's dictionary id, 0 with none, which the connect handshake carries.
unsigned		NETWORK_GetZstdDictId( void );
USHORT			NETWORK_ntohs( ULONG ul );
bool			NETWORK_IsGeoIPAvailable( void );
ULONG			NETWORK_GetCountryIndexFromAddress( NETADDRESS_s Address );
const char		*NETWORK_GetCountryCodeFromIndex( ULONG ulIndex, bool bGetAlpha3 );
const char		*NETWORK_GetCountryNameFromIndex( ULONG ulIndex );
USHORT			NETWORK_GetLocalPort( void );
// [rc4l] The IPv4 address the game socket bound in network byte order, INADDR_ANY unless -useip named one.
ULONG			NETWORK_GetBoundInAddr( void );
// [rc4l] When the datagram NETWORK_GetPackets last returned arrived (features/net-transport), on I_MSTime's clock.
unsigned		NETWORK_GetArrivalMS( void );
// [rc4l] Starts or stops a server's receive thread on the game socket (features/net-transport/recvthread.h).
void			NETWORK_SetReceiveThread( bool bOn );

const TArray<NetworkPWAD>&	NETWORK_GetPWADList( void ); // [RC]
const TArray<NetworkPWAD>&	NETWORK_GetAuthenticatedWADsList( void ); // [SB]
const char		*NETWORK_GetIWAD( void );
void			NETWORK_AddLumpForAuthentication( const LONG LumpNumber );
void			NETWORK_GenerateLumpMD5Hash( const int LumpNum, FString &MD5Hash );
// [Doruk-Aksoy] features/stock-extras -- whether a joining client's lump checksum is ours with any subset of our stock extras.
bool			NETWORK_IsAcceptedLumpChecksum( const char *Checksum );
FString			NETWORK_MapCollectionChecksum( ); // [Dusk]
void			NETWORK_MakeMapCollectionChecksum( ); // [Dusk]

enum { NO_SCRIPT_NETID = -1 };
int				NETWORK_ACSScriptFromNetID( int netid );
int				NETWORK_ACSScriptToNetID( int script );
void			NETWORK_MakeScriptNameIndex();
FName			NETWORK_ReadName( BYTESTREAM_s* bytestream );
void			NETWORK_WriteName( BYTESTREAM_s* bytestream, FName name );

const char		*NETWORK_GetClassNameFromIdentification( USHORT usActorNetworkIndex );
const PClass	*NETWORK_GetClassFromIdentification( USHORT usActorNetworkIndex );

// [BB] Returns true if either "NETSTATE_CLIENT" or a client side demo is played.
bool			NETWORK_InClientMode( );
bool			NETWORK_IsConsolePlayerOrNotInClientMode( const player_t *pPlayer );
bool			NETWORK_IsConsolePlayer( const AActor *pActor );
bool			NETWORK_IsConsolePlayerOrSpiedByConsolePlayerOrNotInClientMode( const player_t *pPlayer );
bool			NETWORK_IsActorClientHandled( const AActor *pActor );
bool			NETWORK_InClientModeAndActorNotClientHandled( const AActor *pActor );
bool			NETWORK_IsClientPredictedSpecial( const int Special );
bool			NETWORK_ShouldActorNotBeSpawned ( const AActor *pSpawner, const PClass *pSpawnType, const bool bForceClientSide = false );

// [BB] Generate a checksum from a ticcmd_t.
SDWORD			NETWORK_Check ( ticcmd_t *pCmd );

// [TP] Announce something to all clients if the server or just print if not
void STACK_ARGS NETWORK_Printf( const char* format, ... ) GCCPRINTF(1,2);

// [BB] Sound attenuation is a float, but we only want to sent a byte for the 
// attenuation to instructs clients to play a sound. The enum is used for the
// conversion of the neccessary attenuation values.
enum
{
	ATTN_INT_NONE,
	ATTN_INT_NORM,
	ATTN_INT_IDLE,
	ATTN_INT_STATIC,
	ATTN_INT_COUNT
};

int				NETWORK_AttenuationFloatToInt ( const float fAttenuation );
float			NETWORK_AttenuationIntToFloat ( const int iAttenuation );


// [Kaori-Chani] features/net-snapshot: what the last launched packet cost on the wire, and
// whether zstd carried it, which a snapshot payload's built size is reported against.
unsigned		NETWORK_GetLastLaunchWireSize( void );
// [Doruk-Aksoy] features/join-admission: the size on the wire of the packet NETWORK_GetPackets gave last.
unsigned		NETWORK_GetReceivedWireSize( void );
bool			NETWORK_GetLastLaunchUsedZstd( void );

// Access functions.
LONG			NETWORK_GetState( void );
void			NETWORK_SetState( LONG lState );

void			I_DoSelect( void );

// DEBUG FUNCTION!
#ifdef	_DEBUG
void	NETWORK_FillBufferWithShit( NETBUFFER_s *pBuffer, ULONG ulSize );
#endif

/**
 * \author BB
 */
template <typename T>
LONG NETWORK_GetFirstFreeID ( void )
{
	T	*pT;

	std::vector<bool> idUsed ( 8192 );

	TThinkerIterator<T>		Iterator;

	while (( pT = Iterator.Next( )))
	{
		if ( (pT->GetID( ) >= 0) )
			idUsed[pT->GetID( )] = true;
	}

	for ( unsigned int i = 0; i < idUsed.size(); i++ )
	{
		if ( idUsed[i] == false )
			return i;
	}

	Printf( "NETWORK_GetFirstFreeID: ID limit reached (>=8192)\n" );
	return ( -1 );
}

#endif	// __NETWORK_H__
