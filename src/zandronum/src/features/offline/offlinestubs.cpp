// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The answers an offline build (ZX_ONLINE off) gives where shared code calls into the features that reach other machines: no servers, no account, no download; hoststubs.cpp answers for hosting and the rest a browser cannot do either.

#include <cstddef>

#include "features/server-browser/browser.h"
#include "features/server-browser/zx_joinserver.h"
#include "features/server-browser/zx_menuchrome.h"
#include "features/identity/zx_identity.h"
#include "features/identity/zx_identitynet.h"
#include "features/addon-catalogue/zx_catalogue.h"
#include "features/net/zx_resolve.h"
#include "features/wad-download/zx_waddownload.h"
#include "features/net-webrtc/zx_webrtc.h"
#include "menu/menu.h"
#include "m_misc.h"
#include "v_video.h"
#include "v_font.h"
#include "c_cvars.h"   // [rc4l] CVAR

// [rc4l] The server browser: an empty list, and no packet ever arrives to parse.
void BROWSER_Construct( void ) {}
void BROWSER_BackgroundTick( void ) {}
void BROWSER_QueryAllServers( void ) {}
void BROWSER_RefreshListedServers( void ) {}
void BROWSER_RecheckServer( ULONG ) {}
void BROWSER_AddServerToList( const NETADDRESS_s & ) {}
void BROWSER_PunchKnockFrom( const NETADDRESS_s & ) {}
void BROWSER_ServerSaidItIsIgnoringUs( const NETADDRESS_s & ) {}
void BROWSER_ServerRegistryRefusedQuery( zx::RegistryStatus ) {}
void BROWSER_ParseServerQuery( BYTESTREAM_s *, bool ) {}
void BROWSER_ParseServerQuerySegment( BYTESTREAM_s *, bool ) {}
bool BROWSER_GetServerList( BYTESTREAM_s * ) { return false; }
bool BROWSER_IsActive( ULONG ) { return false; }
bool BROWSER_IsRechecking( ULONG ) { return false; }
bool BROWSER_IsAwaitingReplyFrom( const NETADDRESS_s & ) { return false; }
bool BROWSER_IsServerRegistryAddress( const NETADDRESS_s & ) { return false; }
LONG BROWSER_GetListIDByAddress( const NETADDRESS_s & ) { return -1; }
const char *BROWSER_GetHostName( ULONG ) { return ""; }
LONG BROWSER_GetNumPWADs( ULONG ) { return 0; }
const char *BROWSER_GetPWADName( ULONG, ULONG ) { return ""; }
unsigned int BROWSER_GetServerRegistryCount( void ) { return 0; }
bool BROWSER_GetServerRegistryStatus( unsigned int, std::string &, int &, zx::RegistryStatus & ) { return false; }

// [rc4l] The account handshake, which needs a server to shake hands with.
void CLIENT_FuaAuthReset( void ) {}
void CLIENT_FuaAuthWriteHello( BYTESTREAM_s * ) {}
bool CLIENT_FuaAuthReadChallenge( BYTESTREAM_s *, bool ) { return false; }
void CLIENT_FuaAuthWriteProof( BYTESTREAM_s * ) {}
bool SERVER_FuaAuthTakeHello( ULONG, const zx::Bytes &, const zx::Bytes & ) { return false; }
void SERVER_FuaAuthWriteChallenge( ULONG, BYTESTREAM_s * ) {}
FuaProof SERVER_FuaAuthReadProof( ULONG, BYTESTREAM_s * ) { return FuaProof::Rejected; }
void SERVER_FuaAuthClearChallenge( ULONG ) {}

namespace zx {

// [rc4l] The player's folder, as the online build's identity gives it, since the continue feature keeps its saves there.
std::string Identity_ConfigRoot( void ) { return std::string( M_GetFuaUserPath( ).GetChars( )); }
int Identity_Instance( void ) { return 0; }
int Identity_InitClientHere( const char * ) { return 0; }
bool Identity_InitServer( const char * ) { return false; }
bool Identity_RandomBytes( size_t, Bytes & ) { return false; }
bool Identity_SwitchToSpare( void ) { return false; }
std::string Identity_ServerRegistryId( int ) { return std::string( ); }

// [rc4l] No catalogue check, since nothing it offers can be hosted.
void CatalogueCheckAtStartup( void ) {}

// [rc4l] No name looked up, with no network to ask.
bool ResolveHostV6( const char *, NETADDRESS_s & ) { return false; }

// [rc4l] Joining a server from the browser, which an offline build never does.
bool IsJoinInFlight( ) { return false; }
const char *JoiningServerName( ) { return ""; }
void SetNoticeTop( int ( * )( void ) ) {}
bool IsServerBrowserOpen( ) { return false; }
bool ConsumeJoinReady( ) { return false; }
void JoinTick( ) {}
void NoteJoinFailed( const char * ) {}
void NoteLinkJoinStarted( const char * ) {}
void DrawJoinReadyNotice( bool ) {}
void SetLeavingLocalGameListener( void ( * )( void ) ) {}

// [rc4l] The server browser's menu here is the stand-in below, which asks the bar above it nothing.
void SetMenuChrome( const MenuChrome * ) {}

namespace waddownload {
void Tick( ) {}
void RegisterDownloadDirEarly( ) {}
void MergeShippedDownloadSites( ) {}
FString FindLocalCopy( const char *, const char * ) { return FString( ); }
FString FindVerifiedCopy( const char *, const char * ) { return FString( ); }
} // namespace waddownload

// [rc4l] Browser players: none to reach, and nothing to answer.
namespace webrtc {
bool CarriesEverything( ) { return false; }
bool IsPeer( const NETADDRESS_s & ) { return false; }
bool Send( const NETADDRESS_s &, const unsigned char *, int ) { return false; }
void HandleOffer( uint32_t, const char *, const NETADDRESS_s & ) {}
void Tick( ) {}
void Leave( const NETADDRESS_s & ) {}
bool AcceptsBrowsers( ) { return false; }
void Shutdown( ) {}
} // namespace webrtc

} // namespace zx

// [rc4l] The class MENUDEF names for the server browser, which in an offline build only says there are no servers to find.
class DFUAServerBrowserMenu : public DOptionMenu
{
	DECLARE_CLASS( DFUAServerBrowserMenu, DOptionMenu )

public:
	void Drawer( )
	{
		static const char *const text = "This build plays offline.";
		screen->DrawText( SmallFont, CR_WHITE, ( screen->GetWidth( ) - SmallFont->StringWidth( text ) * CleanXfac ) / 2,
			screen->GetHeight( ) / 2, text, DTA_CleanNoMove, true, TAG_DONE );
	}
};
IMPLEMENT_CLASS( DFUAServerBrowserMenu )
