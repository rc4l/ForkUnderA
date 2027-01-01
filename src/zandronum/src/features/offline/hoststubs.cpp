// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The answers a build that cannot host gives, an offline build's and a browser's: no host, no punch or reach test, no port mapping, no download server and no update.

#include "features/server-hosting/zx_hosting.h"
#include "features/server-hosting/zx_hostwatchdog.h"
#include "features/server-hosting/zx_punchclient.h"
#include "features/server-hosting/zx_reachprobe.h"
#include "features/port-mapping/zx_portmap.h"
#include "features/wad-serve/zx_wadserve.h"
#include "features/updater/zx_updater.h"
#include "c_console.h"
#include "c_cvars.h"   // [rc4l] CVAR

void SERVER_FUA_AnnounceReadyOnce( void ) {}
void SERVER_FUA_HeedHostStop( void ) {}

namespace zx {

// [rc4l] Hosting never starts, so there is no host to ask about.
std::string HostWholePath( const char *path ) { return path; }
bool HostStart( const HostConfig & ) { Printf( "This build cannot host a game.\n" ); return false; }
void HostStop( void ) {}
void HostForget( void ) {}
HostReach HostReachability( void ) { return HostReach::NotPublic; }
const char *HostReason( void ) { return ""; }
const HostConfig &HostCurrentConfig( void ) { static const HostConfig none = HostConfig( ); return none; }
void HostTick( void ) {}
void HostShutdown( void ) {}
HostState HostCurrentState( void ) { return HostState::Idle; }
bool HostIsActive( void ) { return false; }
unsigned HostGeneration( void ) { return 0; }
bool HostEndedByUs( unsigned ) { return false; }
bool HostTakeReadyEdge( void ) { return false; }
void HostDropReadyEdge( void ) {}
FString HostConnectAddress( void ) { return FString( ); }
const char *HostRconSecret( void ) { return ""; }
bool HostOwnsAddress( const FString & ) { return false; }
void HostChildEcho( const char * ) {}
void HostChildAnnounceReachable( void ) {}
void HostWatchdogInit( void ) {}
void SetHostingListener( HostingListener ) {}
bool PunchRequestFor( const NETADDRESS_s &, bool ) { return false; }
void PunchCookieArrived( const NETADDRESS_s &, const char * ) {}
void PunchResultArrived( int ) {}
void ReachProbeCookieArrived( const char * ) {}
void ReachProbeSetPublicIp( const char * ) {}
void ReachProbeRequest( int ) {}
void ReachProbeTick( void ) {}
ProbePhase ReachProbeStatus( int ) { return ProbePhase::Idle; }
void ReachProbeRelease( void ) {}
std::string ReachProbePublicIp( void ) { return std::string( ); }
void PortMapShutdown( void ) {}
const char *PortMapStatusText( void ) { return ""; }

namespace wadserve {
int Port( ) { return 0; }
bool PrefersMirrors( ) { return false; }
void Tick( ) {}
} // namespace wadserve

// [rc4l] The menu's Check for updates row, shown off and greyed out, since there is nothing to check and a browser's page is its own update.
CVAR( Bool, cl_fua_update_notify, false, CVAR_NOSET )
CVAR( Bool, cl_fua_update_choosable, false, CVAR_NOSET )

namespace updater {
bool IsAvailable( ) { return false; }
const char *Tag( ) { return ""; }
void Tick( ) {}
} // namespace updater

} // namespace zx
