// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

// [rc4l] networkheaders.h rather than a raw <windows.h>. The build reshapes the modern Windows
// SDK into the legacy DirectX layout under dxsdk/, and that directory is on the include path -- so
// an unqualified windows.h finds the reshaped winnt.h and fails with two hundred C2733s naming
// intrinsics. This header is how every other engine file gets there, and it works.
//
// It must come FIRST, before any engine header: doomtype.h and friends pull in parts of the SDK
// themselves, and once they have, the reshaped copy is already the one in play.
#include "networkheaders.h"

#include "features/server-hosting/zx_hosting.h"
#include "features/server-hosting/zx_hostprocess.h"
#include "features/port-mapping/zx_portmap.h"
#include "features/server-hosting/computation/hostport_compute.h" // [rc4l] shared with the reach panel

#include "doomtype.h"
#include "c_dispatch.h"
#include "i_system.h"
#include "w_wad.h"
#include "m_argv.h"
#include "m_random.h"
// [rc4l] NETWORK_GetLocalPort: the port the server ACTUALLY bound, which is what the ready line
// carries. networkheaders.h is already first above, so this is safe to add here.
#include "network.h"
#include "sv_main.h"		// [MGOOOOOO] SERVER_Destruct
#include "templates.h"
#include "v_text.h"

#include <chrono>
#include <cstring>		// strlen
#include <string>
#include <thread>

#include <stdlib.h>		// _fullpath, realpath

#ifndef _WIN32
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <signal.h>
#include <sys/stat.h>
#include <unistd.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif
#endif

namespace zx
{

namespace
{
// Our own pid, for the child to watch. No engine helper exists for this and it is two lines.
int OurProcessId( void )
{
#ifdef _WIN32
	return static_cast<int>( GetCurrentProcessId( ));
#else
	return static_cast<int>( getpid( ));
#endif
}

// [MGOOOOOO] This program's own file: argv[0] is whatever was typed, and the bare name a batch file, the Run box or a desktop entry gives starts nothing.
std::string OurProgram( void )
{
#ifdef _WIN32
	char path[MAX_PATH];
	const DWORD len = GetModuleFileNameA( NULL, path, MAX_PATH );
	if (( len > 0 ) && ( len < MAX_PATH ))
		return path;
#elif defined( __linux__ )
	char path[PATH_MAX];
	const ssize_t len = readlink( "/proc/self/exe", path, sizeof( path ));
	if (( len > 0 ) && ( len < static_cast<ssize_t>( sizeof( path ))))
		return std::string( path, len );
#elif defined( __APPLE__ )
	char path[PATH_MAX];
	uint32_t size = sizeof( path );
	if ( _NSGetExecutablePath( path, &size ) == 0 )
		return path;
#endif
	return Args->GetArg( 0 );
}

#ifndef _WIN32
bool IsSameFile( const char *a, const char *b )
{
	struct stat first, second;
	return ( stat( a, &first ) == 0 ) && ( stat( b, &second ) == 0 ) && ( first.st_dev == second.st_dev ) && ( first.st_ino == second.st_ino );
}
#endif

} // namespace

//*****************************************************************************
//
// [rc4l] The line a server we started prints once it is genuinely up.
//
// A MARKER WE OWN, rather than a grep for one of the engine's own startup messages. Matching prose
// like "UDP Initialized" would mean the readiness of every hosted server depends on nobody ever
// rewording a Printf -- and the failure, if someone did, is a host that spins forever with no
// explanation. This string is a contract between two pieces of our own code, so it can only break
// deliberately.
//
const char *const kReadyMarker = "[fua-host] ready";

// [rc4l] And the second one: the registry reached us from outside. See the header for why this is
// the only reachability test worth trusting.
const char *const kReachableMarker = "[fua-host] reachable";

namespace
{

HostLifecycle	g_Life;
bool			g_bReadyEdge	= false;
bool			g_bJoinWanted	= false;	// [MGOOOOOO] nobody has gone elsewhere since this server was started
// [rc4l] Whether the game joins the server by itself once it listens, rather than a menu doing it (HostJoinWhenReady).
bool g_bJoinWhenReady = false;
HostReach		g_Reach			= HostReach::NotPublic;
unsigned		g_Generation	= 0;
int				g_PublicMs		= 0;
HostConfig		g_Config;
FString			g_Secret;
FString			g_Address;
std::string		g_Pending;			// child output not yet scanned for the marker
FString			g_Recent;			// the tail, for the panel
int				g_LastTickMs	= 0;

// Enough to explain a failure, little enough that a chatty server cannot grow it without bound.
const size_t kMaxRecent = 4096;

// [MGOOOOOO] Where our server is reached from here, which is the one address it is held to when we are, and as a client on it reads that address.
void SetHostAddress( int port )
{
	g_Address.Format( "%s:%d", g_Config.bindIp.empty( ) ? "127.0.0.1" : g_Config.bindIp.c_str( ), port );
}

// [rc4l] Ninety seconds, which is three announcements rather than the two a minute allowed.
//
// A minute was the same 60 seconds the registry uses to sweep a server it never managed to verify,
// so the two clocks ran together and the retry could never beat the verdict. Servers announce every
// 30 seconds and each announcement now gets a fresh verification request, so the question is simply
// how many attempts fit before we answer. Two is not enough when the first can be lost in transit
// and the countdown does not start until the server is up, part way into the first interval.
//
// Waiting longer is cheap because the panel says "checking" meanwhile, which is true. Saying
// "nothing reached this port" to somebody whose port forward works is not, and it costs them an
// evening in their router.
const int kReachTimeoutMs = 90000;

// [rc4l] Long enough that guessing it is not a strategy, and it only has to survive the lifetime of
// one process. Drawn from the engine's RNG rather than anything the player can influence, and never
// written to disk or shown -- a host who can read it gains nothing they do not already have.
FString MakeSecret( void )
{
	static const char *const kAlphabet = "abcdefghijklmnopqrstuvwxyz0123456789";
	FString out;

	for ( int i = 0; i < 24; ++i )
		out += kAlphabet[M_Random( ) % 36];

	return out;
}

void RememberOutput( const std::string &text )
{
	if ( text.empty( ))
		return;

	g_Recent += text.c_str( );

	if ( g_Recent.Len( ) > kMaxRecent )
		g_Recent = g_Recent.Right( kMaxRecent );
}

} // namespace

static void HostStopBlocking( void );

std::string HostWholePath( const char *path )
{
#ifdef _WIN32
	char *const whole = _fullpath( NULL, path, 0 );
#else
	char folder[PATH_MAX];
	if ( getcwd( folder, sizeof( folder )) != NULL )
	{
		const std::string folded = ComputeWholePath( folder, path );
		if ( IsSameFile( folded.c_str( ), path ))
			return folded;
	}

	// [MGOOOOOO] A ".." behind a linked folder leads somewhere else than it reads, so only there the links are followed.
	char *const whole = realpath( path, NULL );
#endif
	if ( whole == NULL )
		return path;

	FString out = whole;
	free( whole );
#ifdef _WIN32
	FixPathSeperator( out );
#endif
	return out.GetChars( );
}

//*****************************************************************************
//
// [rc4l] See the call site: every file we already have open is named by its real path, so the child
// can find it wherever the player keeps it.
// [MGOOOOOO] And one that isn't open but found by a path, as a server is given none with a ".." in it.
static std::string LoadedPath( const std::string &file )
{
	const char *path = W_GetLoadedWadPath( file.c_str( ));
	if (( path != NULL ) && ( *path != 0 ))
		return HostWholePath( path );
	return (( file.find_first_of( "/\\" ) != std::string::npos ) && FileExists( file.c_str( ))) ? HostWholePath( file.c_str( )) : file;
}

static void UpgradeToLoadedPaths( HostConfig &config )
{
	config.iwad = LoadedPath( config.iwad );
	for ( size_t i = 0; i < config.pwads.size( ); ++i )
		config.pwads[i] = LoadedPath( config.pwads[i] );
}

bool HostStart( const HostConfig &typed )
{
	HostConfig config = typed;

	// Never reused, so a stale reference to an earlier host can always be told apart from this one.
	// [MGOOOOOO] Counted before anything can fail, as the server we had is ended either way.
	++g_Generation;

	// [rc4l] Bare names into the paths we opened them from, for every file we are actually holding.
	// The child searches the wad directories for whatever it is handed, so a mod loaded from
	// anywhere else -- a downloads folder, the usual home of a freshly fetched mod -- silently did
	// not load, and the server came up with fewer files than the player. The only visible symptom
	// was the join being refused for a file the player could see was right there.
	//
	// Names it cannot match are left alone: a catalogue entry already gives full paths, and one of
	// those is not a name we are holding.
	UpgradeToLoadedPaths( config );

	// [MGOOOOOO] Said here, on the panel, rather than found out from a server that runs without it.
	const std::string fault = ComputeHostConfigFault( config );
	if ( fault.empty( ) == false )
	{
		HostStopBlocking( );
		g_Life = StepHostLifecycle( HostLifecycle( ), HostEvent::SpawnFailed, fault );
		Printf( TEXTCOLOR_RED "%s\n", fault.c_str( ));
		return false;
	}

	// [rc4l] A join still owed to an earlier server is not owed to this one.
	HostDropReadyEdge( );

	// The blocking stop, deliberately: the new child needs the old one's port, and
	// HostProcessStart refuses to spawn while a child is still held.
	HostStopBlocking( );

	g_Config = config;
	g_Secret = MakeSecret( );
	g_Recent = "";
	g_Pending.clear( );
	g_LastTickMs = static_cast<int>( I_MSTime( ));
	g_bJoinWanted = true;

	g_Config.rconSecret = g_Secret.GetChars( );
	g_Config.parentPid = OurProcessId( );
	// [MGOOOOOO] What our own -useip came to rather than what it says, as the server falls back to every address where we did.
	g_Config.bindIp = ComputeHostBindIp( static_cast<uint32_t>( NETWORK_GetBoundInAddr( )));

	// A server is the same binary as we are, so it can never be a different build from the one the
	// player is running, which is a whole class of version-mismatch failure that cannot arise.
	const std::vector<std::string> args = BuildHostArgs( OurProgram( ), g_Config );

	// [rc4l] What the child is actually told, every time, whoever asked. fua_host printed its plan and
	// the HOST panel printed nothing, so the one path a player uses was the one with no record of what
	// it did -- and "it loaded the wrong files" had nowhere to be checked.
	Printf( "hosting: -iwad %s\n", g_Config.iwad.empty( ) ? "(none)" : g_Config.iwad.c_str( ));
	for ( size_t i = 0; i < g_Config.pwads.size( ); ++i )
		Printf( "hosting:   -file %s\n", g_Config.pwads[i].c_str( ));
	for ( size_t i = 0; i < g_Config.execRemixCfgs.size( ); ++i )
		Printf( "hosting:   +exec %s\n", g_Config.execRemixCfgs[i].c_str( ));
	if ( !g_Config.execCfg.empty( ))
		Printf( "hosting:   +exec %s\n", g_Config.execCfg.c_str( ));
	Printf( "hosting:   +map %s\n", g_Config.map.empty( ) ? "(none)" : g_Config.map.c_str( ));

	std::string error;
	if ( HostProcessStart( args, error ) == false )
	{
		g_Life = StepHostLifecycle( HostLifecycle( ), HostEvent::SpawnFailed, error );
		return false;
	}

	g_Life = StepHostLifecycle( HostLifecycle( ), HostEvent::Spawned, "" );

	// A local server was never meant to be reachable from outside, so there is nothing to wait for
	// and nothing to report -- saying "unreachable" about it would be answering a question nobody
	// asked, in a way that reads as a fault.
	g_Reach = config.advertise ? HostReach::Waiting : HostReach::NotPublic;
	g_PublicMs = 0;

	// [rc4l] The router is NOT asked yet, deliberately. Nothing here knows which port the server will
	// end up on -- NETWORK_Construct falls back to the next free one and only the child finds out --
	// so mapping the requested port now would forward a port the server may never listen on: a hole
	// in somebody's network leading nowhere, and a public server unreachable for a reason the
	// reachability check cannot explain. The mapping is opened on the ready line, where the real port
	// is known.

	SetHostAddress( ResolveHostPort( g_Config.port, 10666 ));

	return true;
}

//*****************************************************************************
//
// [rc4l] The interactive stop, and it must NOT block: this runs on the game loop, and the old
// synchronous version sat in a waitpid/usleep loop for up to three seconds while the child wound
// down -- which on macOS is the spinning beachball every time a server was stopped. The child is
// ASKED to stop here; HostTick observes the actual exit through the ordinary child-exited path,
// and the Stopping state's own timeout (the state machine's contract says "the caller kills the
// process on this same signal") escalates to a kill if it will not go.
void HostStop( void )
{
	if ( HostHoldsProcess( g_Life.state ))
		g_Life = StepHostLifecycle( g_Life, HostEvent::StopRequested, "" );

	HostProcessRequestStop( );

	// Give the port back. A mapping left behind is a hole in somebody's network that outlives the
	// game that asked for it, and the lease is a backstop for the crash case, not a substitute.
	PortMapClose( );

	g_Secret = "";
	g_Address = "";
	g_bReadyEdge = false;
	g_Reach = HostReach::NotPublic;
	g_PublicMs = 0;
}

//*****************************************************************************
//
// [rc4l] The stop for callers that cannot tick afterwards: process exit, and HostStart replacing a
// running server (the new child needs the old one's port, and HostProcessStart refuses while one
// is live). Blocks up to three seconds -- acceptable exactly and only on those paths.
static void HostStopBlocking( void )
{
	if ( HostHoldsProcess( g_Life.state ))
		g_Life = StepHostLifecycle( g_Life, HostEvent::StopRequested, "" );

	HostProcessStop( );

	// Straight to a terminal state: the process is gone by the time HostProcessStop returns, so
	// waiting for an exit notification that has already happened would hang the UI in Stopping.
	if ( g_Life.state == HostState::Stopping )
		g_Life = StepHostLifecycle( g_Life, HostEvent::ChildExited, "" );

	PortMapClose( );

	g_Secret = "";
	g_Address = "";
	g_bReadyEdge = false;
	g_Reach = HostReach::NotPublic;
	g_PublicMs = 0;
}

//*****************************************************************************
//
void HostTick( void )
{
	if ( IsHostFinished( g_Life.state ))
		return;

	const int now = static_cast<int>( I_MSTime( ));
	const int elapsed = now - g_LastTickMs;
	const int delta = ( elapsed > 0 ) ? elapsed : 0;
	g_LastTickMs = now;

	// Drain first. A child that died with something to say must have said it before we notice the
	// death, or the failure arrives with no reason attached.
	const std::string chunk = HostProcessReadOutput( );
	if ( chunk.empty( ) == false )
	{
		RememberOutput( chunk );

		// Watched for the whole life of the server, not only while it is starting: the registry
		// verifies on its own schedule, and it is usually well after the server is up.
		// [MGOOOOOO] In what came before as well, since a full pipe hands a line over in two parts.
		if (( g_Reach == HostReach::Waiting )
			&& (( chunk.find( kReachableMarker ) != std::string::npos ) || ( strstr( g_Recent.GetChars( ), kReachableMarker ) != NULL )))
		{
			g_Reach = HostReach::Reachable;
		}

		if ( g_Life.state == HostState::Starting )
		{
			g_Pending += chunk;

			int boundPort = 0;
			if ( ParseHostReadyLine( g_Pending, &boundPort ))
			{
				// [rc4l] Believe the child over our own request. Asking for a port that is already
				// taken does not fail -- NETWORK_Construct binds the next one free -- so the address
				// built at launch from g_Config.port can point at somebody ELSE'S server. When it did,
				// the panel advertised their address and the auto-join walked the player into their
				// game, where the file check failed and read as "it hosted the wrong thing".
				if ( boundPort > 0 )
				{
					SetHostAddress( boundPort );

					// [rc4l] Through the shared decision, so the message and the reachability panel
					// can never disagree about whether the server moved. PortDriftNeedsWarning is the
					// same call the panel uses to pick which port it reports on.
					const int wantedPort = ResolveHostPort( g_Config.port, 10666 );

					if ( PortDriftNeedsWarning( boundPort, wantedPort ))
					{
						// [rc4l] Say what it MEANS, not just what happened. "The server is on 10668"
						// is a fact nobody can act on; a forwarded port that no longer matches is the
						// likeliest reason a setup that used to work stops working, and the player is
						// the only one who can fix it because we cannot forward a port for them.
						Printf( TEXTCOLOR_GOLD "Port %d was already in use, so the server is on %d "
							"instead. If you forwarded %d on your router, players outside your "
							"network will not be able to reach this server.\n" TEXTCOLOR_NORMAL,
							wantedPort, boundPort, wantedPort );
					}
				}

				// [rc4l] Now the router can be asked, and asked for the RIGHT port -- ONLY for a
				// public server, which is already an explicit choice on an explicit tab. A game that
				// quietly opened ports on somebody's network would be doing the thing routers switch
				// UPnP off to prevent.
				//
				// It still runs before the registry check and still never replaces it: a router
				// agreeing proves a router agreed, and behind carrier-grade NAT that happens while the
				// server stays invisible.
				if ( g_Config.advertise )
				{
					PortMapOpen( ( boundPort > 0 ) ? boundPort
						: ResolveHostPort( g_Config.port, 10666 ), g_Config.hostName.c_str( ));
				}

				g_Life = StepHostLifecycle( g_Life, HostEvent::ReadyObserved, "" );
				g_Pending.clear( );

				// Raised only on the transition, and only if the transition actually happened.
				// Whoever is watching gets exactly one chance to act on it.
				g_bReadyEdge = g_bJoinWanted && HostAcceptsClients( g_Life.state );

				if ( g_bJoinWhenReady && HostTakeReadyEdge( ))
				{
					g_bJoinWhenReady = false;
					FString command;
					command.Format( "connect %s", g_Address.GetChars( ));
					AddCommandString( command.LockBuffer( ));
					command.UnlockBuffer( );
				}
			}
			else if ( g_Pending.size( ) > kMaxRecent )
			{
				// Keep a tail large enough that the marker cannot be split across the boundary.
				g_Pending = g_Pending.substr( g_Pending.size( ) - 256 );
			}
		}
	}

	if (( HostProcessRunning( ) == false ) && HostHoldsProcess( g_Life.state ))
	{
		const std::string tail = g_Recent.GetChars( );
		g_Life = StepHostLifecycle( g_Life, HostEvent::ChildExited,
			ExplainHostFailure( tail, HostProcessExitCode( )));

		// [rc4l] The exit is observed, the output above was the last of it: close the pipe and the
		// handles now. The async HostStop leaves them open ON PURPOSE so this drain keeps working
		// until the child actually goes; with it gone, HostProcessStop is just cleanup.
		HostProcessStop( );
		return;
	}

	if (( g_Reach == HostReach::Waiting ) && HostAcceptsClients( g_Life.state ))
	{
		g_PublicMs += delta;

		// [rc4l] Giving up is a REPORT, not a verdict on the network. The registry verifies within
		// seconds of an announcement, so a minute of silence means the packet is not arriving -- but
		// what the panel says is "we did not hear back", because that is the only thing we know.
		if ( g_PublicMs >= kReachTimeoutMs )
			g_Reach = HostReach::Unreachable;
	}

	g_Life = TickHostLifecycle( g_Life, delta );

	// [rc4l] The escalation the state machine's contract promises: a Stopping that timed out has
	// moved to Stopped while the child is still alive, so kill it now -- SIGKILL and a momentary
	// reap, nothing the game loop can beachball on. Without this, a child that ignored SIGTERM
	// would outlive its own "Stopped" panel forever.
	if ( IsHostFinished( g_Life.state ) && HostProcessRunning( ))
		HostProcessKill( );
}

//*****************************************************************************
//
void HostForget( void )
{
	// Refuses while anything is still running: "forget" would then mean losing the handle to a
	// process we are still responsible for, which is how orphans are made.
	if ( HostHoldsProcess( g_Life.state ))
		return;

	g_Life = HostLifecycle( );
	g_Recent = "";
	g_Pending.clear( );
}

//*****************************************************************************
//
void HostShutdown( void )
{
	// Blocking on purpose: the process is exiting, there are no more ticks to reap the child, and
	// an orphaned server outliving the game is the one outcome this call exists to prevent.
	HostStopBlocking( );
}

unsigned HostGeneration( void )
{
	return g_Generation;
}

HostReach HostReachability( void )
{
	return g_Reach;
}

HostState HostCurrentState( void )
{
	return g_Life.state;
}

const char *HostReason( void )
{
	return g_Life.reason.c_str( );
}

bool HostIsActive( void )
{
	return HostHoldsProcess( g_Life.state );
}

bool HostIsReady( void )
{
	return HostAcceptsClients( g_Life.state );
}

bool HostTakeReadyEdge( void )
{
	const bool bWas = g_bReadyEdge;
	g_bReadyEdge = false;
	return bWas;
}

void HostJoinWhenReady( void )
{
	g_bJoinWhenReady = true;
}

void HostDropReadyEdge( void )
{
	g_bJoinWhenReady = false;
	g_bJoinWanted = false;
	g_bReadyEdge = false;
}

FString HostConnectAddress( void )
{
	return g_Address;
}

const char *HostRconSecret( void )
{
	return g_Secret.GetChars( );
}

//*****************************************************************************
//
bool HostOwnsAddress( const FString &address )
{
	// [rc4l] Bound to the address of the server WE STARTED, and only while we still hold it. Keying
	// the auto-login on "is this loopback" instead would hand administrator rights on any local
	// server to anyone who merely pointed a client at it -- including one they did not start.
	if ( HostIsActive( ) == false )
		return false;
	if ( g_Address.IsEmpty( ) || g_Secret.IsEmpty( ))
		return false;

	return ( address.CompareNoCase( g_Address ) == 0 );
}

const char *HostRecentOutput( void )
{
	return g_Recent.GetChars( );
}

const HostConfig &HostCurrentConfig( void )
{
	return g_Config;
}

} // namespace zx

//*****************************************************************************
//
// [rc4l] CHILD SIDE. Everything above this line runs in the game; everything below runs in the
// server the game started, and the only thing they share is the pipe.
//
namespace zx
{

namespace
{

// Whether this process was started by a game rather than by a person. Answered once: Args is stable
// and the question is asked on every console line.
bool StartedByAGame( void )
{
	static int cached = -1;

	if ( cached < 0 )
		cached = (( Args != NULL ) && ( Args->CheckParm( "-fua_hostparent" ) != 0 )) ? 1 : 0;

	return ( cached == 1 );
}

// Straight to the inherited handle. No engine console machinery in the way -- see the header for why
// -stdout is the wrong road, and note that this must not itself Printf or it would recurse.
// [MGOOOOOO] The game that started us empties the pipe only between its frames, so while it loads a level a full pipe takes no more, and a server that waited for room stood still for everyone on it.
void WriteUpThePipe( const char *text, bool bMustArrive )
{
#ifdef _WIN32
	static HANDLE hOut = INVALID_HANDLE_VALUE;
	if ( hOut == INVALID_HANDLE_VALUE )
	{
		hOut = GetStdHandle( STD_OUTPUT_HANDLE );
		DWORD mode = PIPE_READMODE_BYTE | PIPE_NOWAIT;
		SetNamedPipeHandleState( hOut, &mode, NULL, NULL );
	}

	if (( hOut == NULL ) || ( hOut == INVALID_HANDLE_VALUE ))
		return;
#else
	static bool bSet = false;
	if ( bSet == false )
	{
		bSet = true;
		fcntl( STDOUT_FILENO, F_SETFL, fcntl( STDOUT_FILENO, F_GETFL, 0 ) | O_NONBLOCK );
	}
#endif

	const size_t len = strlen( text );
	size_t done = 0;
	while ( done < len )
	{
#ifdef _WIN32
		DWORD written = 0;
		if ( WriteFile( hOut, text + done, static_cast<DWORD>( len - done ), &written, NULL ) == FALSE )
			return;
#else
		ssize_t written = write( STDOUT_FILENO, text + done, len - done );
		if (( written < 0 ) && ( errno != EAGAIN ) && ( errno != EINTR ))
			return;
		if ( written < 0 )
			written = 0;
#endif
		done += written;

		if (( done < len ) && ( written == 0 ))
		{
			if ( bMustArrive == false )
				return;
			std::this_thread::sleep_for( std::chrono::milliseconds( 5 ));
		}
	}
}

// [MGOOOOOO] How the game that started us asks us to go (HostProcessRequestStop): an event on Windows, SIGTERM elsewhere, listened for from the moment we are up.
#ifdef _WIN32
HANDLE g_hStopAsked = NULL;
#else
volatile sig_atomic_t g_StopAsked = 0;

void OnStopAsked( int )
{
	g_StopAsked = 1;
}
#endif

void ListenForStop( void )
{
#ifdef _WIN32
	g_hStopAsked = CreateEventA( NULL, TRUE, FALSE, ComputeHostStopEvent( GetCurrentProcessId( )).c_str( ));
#else
	signal( SIGTERM, OnStopAsked );
#endif
}

bool StopAsked( void )
{
#ifdef _WIN32
	return ( g_hStopAsked != NULL ) && ( WaitForSingleObject( g_hStopAsked, 0 ) == WAIT_OBJECT_0 );
#else
	return ( g_StopAsked != 0 );
#endif
}

} // namespace

void HostChildHeedStop( void )
{
	if ( StopAsked( ) == false )
		return;

	SERVER_Destruct( );

	// [MGOOOOOO] Not exit( ), which would write this server's settings over its host's, as both keep them in the one file.
#ifdef _WIN32
	TerminateProcess( GetCurrentProcess( ), 0 );
#else
	_exit( 0 );
#endif
}

void HostChildEcho( const char *text )
{
	if (( text == NULL ) || ( StartedByAGame( ) == false ))
		return;

	WriteUpThePipe( text, false );
}

void HostChildAnnounceReachable( void )
{
	static bool bAnnounced = false;

	if ( bAnnounced || ( StartedByAGame( ) == false ))
		return;

	bAnnounced = true;

	FString line;
	line.Format( "\n%s\n", kReachableMarker );
	WriteUpThePipe( line.GetChars( ), true );
}

void HostChildAnnounceReady( void )
{
	static bool bAnnounced = false;

	if ( bAnnounced || ( StartedByAGame( ) == false ))
		return;

	bAnnounced = true;
	ListenForStop( );

	// [rc4l] The port we ACTUALLY bound, which is not necessarily the one we were told to use:
	// NETWORK_Construct falls back to the next free port rather than failing. The parent cannot know
	// this and has no way to ask, so it is said here, on the one channel that is definitely ours.
	FString line;
	line.Format( "\n%s %u\n", kReadyMarker, static_cast<unsigned int>( NETWORK_GetLocalPort( )));
	WriteUpThePipe( line.GetChars( ), true );
}

} // namespace zx

//*****************************************************************************
//
void SERVER_FUA_AnnounceReadyOnce( void )
{
	zx::HostChildAnnounceReady( );
}

void SERVER_FUA_HeedHostStop( void )
{
	zx::HostChildHeedStop( );
}
