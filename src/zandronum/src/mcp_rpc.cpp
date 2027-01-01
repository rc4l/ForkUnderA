//
// mcp_rpc.cpp -- the "programmable engine" RPC dispatch for the native MCP bridge (ENGINE-FACING).
//
// mcp_bridge.cpp owns the socket and queue and hands each request here on the MAIN THREAD (so every
// handler touches engine state safely). Wire framing is the tested pure core in
// features/mcp-bridge/computation/mcprpc_compute. Compiled only when FUA_MCP_BRIDGE is defined.
//
// Command families:
//   ping / capabilities / console.exec
//   sim.tic sim.hash sim.seed sim.pause sim.resume sim.step sim.snapshot sim.restore   (determinism)
//   state.player state.actors world.actors world.sectors view.angle                    (structured state)
//   net.state net.clients net.hostdiag net.bandwidth                                   (netgames)
//   input.event                                                                        (input injection)
//
#include "doomtype.h"
#include "doomstat.h"
#include "c_dispatch.h"
#include "d_event.h"
#include "d_player.h"
#include "actor.h"
#include "p_local.h"
#include "m_fixed.h"
#include "tables.h"
#include "g_level.h"
#include "g_game.h"
#include "m_joy.h"
#include "network.h"
#include "r_state.h"
#include "r_utility.h"   // R_ResetViewInterpolation: snap the view after a camera move
#include "s_sound.h"   // [MGOOOOOO] S_ListenerUpsideDown
#include "m_random.h"
#include "zstring.h"
#include "m_cheat.h"
#include "d_protocol.h"
#include "v_video.h"   // [rc4l] screen, for input.windowpoint
#include "mcp_hud.h"
#include "mcp_ticprof.h"
#include "mcp_simtrace.h"
#include "mcp_acsprofile.h"
#include "features/server-browser/browser.h"
#include "features/continue/zx_continue.h"
#include "features/identity/zx_identity.h"
#include "version.h"
#include "network.h"
#include "sv_main.h" // [rc4l] SERVER_SERVERREGISTRY_GetListingProof, for net.hostdiag
#include "cl_main.h" // [rc4l] the client's connection and server tic, for net.state
#include "r_data/sprites.h" // [rc4l] spritedef_t, for world.actors
#include "r_data/colormaps.h" // [rc4l] FDynamicColormap, for world.sectorstate
#include "r_data/r_translate.h" // [Doruk-Aksoy] TranslationToTable, for world.translation
#include "v_palette.h" // [Doruk-Aksoy] GPalette, for world.translation
#include "features/trnslate/trnslate.h" // [Doruk-Aksoy] R_FindCustomTranslation, for world.translation
#include "p_effect.h" // [Doruk-Aksoy] Particles, for world.particles
#include "sound/i_soundinternal.h" // [MGOOOOOO] ReverbContainer, for world.sectorstate
#include "g_shared/a_sharedglobal.h" // [Doruk-Aksoy] DEarthquake, for world.quakes
#include "statnums.h" // [Doruk-Aksoy] STAT_EARTHQUAKE
#include "g_shared/a_pickups.h" // [rc4l] AInventory, which world.actors leaves out when carried
#include "features/actormaterials/actormaterials.h" // [Kaori-Chani] for world.actors
#include "features/change-model/changemodel.h" // [Doruk-Aksoy] SpecText, for world.actors
#include "features/mcp-bridge/computation/netrpc_compute.h"
#include "features/net-snapshot/ghostactor.h"	// [Doruk-Aksoy] MirrorCount, MirrorAt, MirrorPlayerNum, for world.actors
#include "features/net-snapshot/computation/shownlog_compute.h"	// [Kaori-Chani] player.shown
#include "features/sticky/sticky.h"	// [Kaori-Chani] ViewerAlpha, for world.actors
#include "features/reverse-gravity/reversegravity.h"	// [MGOOOOOO] HalfTurned, for world.actors
#include "features/decorate-uzdoom/spritelook.h"	// [Kaori-Chani] ShownStartsOf, for world.actors
#include "features/dynlights/dynlight.h"	// [Doruk-Aksoy] ADynamicLight, a light row's light
#include "features/net-session/netrole.h"
#include "features/net-protocol/lineflags.h"
#include "mcp_sample.h"
#include "textures/textures.h"
#include "features/gamecopy/tintsubject.h"   // [rc4l] DamageTint_SectorDamage

#include "features/mcp-bridge/computation/mcprpc_compute.h"

#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <stdlib.h>
#include "features/json/computation/json_compute.h"
#include "features/telemetry/telemetry.h"
#include "g_shared/sbar.h"	// [rc4l] ST_FormatMapName
#include "features/decorate-uzdoom/mugshot.h"	// [Doruk-Aksoy] LastLocalMugShotState for player.camera
#include "features/fov-interp/fovinterp.h"	// [Doruk-Aksoy] the view's FOV for player.camera
#include "features/rendersettings/rendersettings.h"	// [Doruk-Aksoy] glset's bright fog, for sim.tic
#include "features/portals/portals.h"	// [Doruk-Aksoy] world.skybox reads the portal table
#include "features/portals/linkedgroups.h"	// [Doruk-Aksoy] world.portals reads the group links

extern fixed_t forwardmove[4], sidemove[4];	// [Doruk-Aksoy] g_game.cpp's moves, for sim.tic

// From mcp_bridge.cpp -- send one framed NDJSON line to every connected client (thread-safe).
void MCP_Bridge_SendJson( const char *json );
// [rc4l] From mcp_bridge.cpp, the line answering the request being dispatched, sent to its client alone.
void MCP_Bridge_Reply( const char *json );
// From mcp_event.cpp -- post a synthetic input event.
void MCP_PostInputEvent( int type, int subtype, int data1, int data2, int data3, int x, int y );

extern DWORD rngseed; // m_random.h: the base seed all RNGs derive from

namespace
{
	using namespace zx::mcp;

	// --- sim-step state (advance N tics then refreeze) ----------------------
	bool g_stepping   = false;
	long g_stepTarget = 0;

	// --- tic-scheduled cheat (sim.cheatat; fired by MCP_SimPreTic) ----------
	bool g_cheatAtArmed = false;
	int g_cheatAtTic    = 0;
	int g_cheatAtCheat  = 0;

	// --- tic-scheduled pause (sim.pauseat; fired by MCP_SimPreTic) ----------
	// The free-running stretch between launch and a wall-clock sim.pause is the
	// nondeterministic catch-up-batching mode, so lockstep scenarios must freeze at an
	// EXACT tic instead.
	bool g_pauseAtArmed = false;
	// [Doruk-Aksoy] Whether the pause in force is one the bridge set, which a demo must not read commands through.
	bool g_bridgePaused = false;
	int g_pauseAtTic    = 0;

	// --- perf capture -------------------------------------------------------
	// Frame timing at the D_DoomLoop seam: MCP_RPC_Tick runs at the TOP of each iteration, so the
	// delta between two Ticks is the FULL just-completed frame. MCP_RPC_MarkRender (anchored right
	// before D_Display) splits that into sim vs render coarsely -- one seam each, none in the hot
	// render path, so backports stay clean.
	typedef std::chrono::steady_clock PerfClock;
	PerfClock::time_point g_frameStart;
	PerfClock::time_point g_renderMark;
	bool   g_haveFrameStart = false;
	bool   g_haveRenderMark = false;
	bool   g_perfCapturing  = false;
	int    g_perfWant       = 0;
	int    g_perfWarmup     = 0; // discard the first few frames of a capture (one-time costs)
	std::vector<double> g_perfTotal, g_perfSim, g_perfRender;
	std::vector<int> g_perfTics;      // sim tics run inside each captured frame
	int g_ticsThisFrame;              // incremented by MCP_SimPreTic, reset per frame

	// --- network RECEIVE bandwidth accounting (per server-command / SVC id) --
	// O(1) integer tally at the client parse funnel; read out here off the hot path.
	unsigned long long    g_svcRecvBytes[256] = { 0 };
	unsigned int          g_svcRecvCount[256] = { 0 };
	PerfClock::time_point g_netStart;
	bool                  g_netStarted = false;

	// --- synthetic analog axis override (controller sticks) -----------------
	// Analog sticks/triggers are hardware-polled into G_BuildTiccmd via I_GetAxes; they never reach
	// the event queue, so input.event can't drive them. Instead the bridge holds a set of axis values
	// and MCP_RPC_OverrideAxes (anchored right after I_GetAxes) stamps them in each tic -- a stick
	// "held" at a position. Deterministic: the same held values feed every tic, running the full
	// deadzone/scale/accel pipeline exactly as a real stick would.
	float g_axisOverride[NUM_JOYAXIS] = { 0 };
	bool  g_axisActive = false;

	double MsSince( PerfClock::time_point a, PerfClock::time_point b )
	{
		return std::chrono::duration<double, std::milli>( b - a ).count();
	}
	double MeanOf( const std::vector<double> &v )
	{
		if ( v.empty() ) return 0.0;
		double s = 0.0; for ( double x : v ) s += x; return s / (double)v.size();
	}

	void SendOk( long id, const std::string &body )
	{
		if ( id < 0 ) return; // fire-and-forget request wants no reply
		MCP_Bridge_Reply( BuildOkResponse( id, body ).c_str() );
	}
	void SendErr( long id, const std::string &msg )
	{
		if ( id < 0 ) return;
		MCP_Bridge_Reply( BuildErrResponse( id, msg ).c_str() );
	}
	void EmitEvent( const char *name, const std::string &data )
	{
		MCP_Bridge_SendJson( BuildEvent( name, data ).c_str() );
	}

	std::string I( long long v ) { return std::to_string( v ); }
	std::string B( bool v )      { return v ? "true" : "false"; }

	// [rc4l] A stable token per state, so a test matches on that rather than on English that is free
	// to be reworded.
	const char *HostDiagStateToken( zx::ListingState state )
	{
		switch ( state )
		{
		case zx::ListingState::NeverAnnounced:   return "never_announced";
		case zx::ListingState::AwaitingAnswer:   return "awaiting_answer";
		case zx::ListingState::Refused:          return "refused";
		case zx::ListingState::ListedUnverified: return "listed_unverified";
		case zx::ListingState::ListedVerified:   return "listed_verified";
		case zx::ListingState::ListedStale:      return "listed_stale";
		}
		return "unknown";
	}

	bool InLevel() { return gamestate == GS_LEVEL; }

	// The `paused` flag only freezes the LOCAL single-player P_Ticker. A server/client runs its sim
	// off network tics (TryRunTics), so pause/step can't hold the world still there -- report that
	// plainly instead of silently doing nothing.
	bool IsNetInstance()
	{
		return zx::net::IsServer() || zx::net::IsClient();
	}

	// Deterministic fingerprint of the sim: level clock + RNG position + every actor's transform &
	// health, mixed in thinker-list order (stable across save/load round-trips). Two instances at the
	// same level.time with identical simulation return the same value; a mismatch is a desync.
	// [Doruk-Aksoy] withRng mixes in StaticSumSeeds, the spawn, ACS, chase and damage streams' places; sim.rngdump lists every game stream.
	// Either scope skips attached dynamic-light actors: they are client-side eye candy
	// spawned into the thinker list whose population couples to rendering, and hashing them
	// makes a bit-identical gameplay sim look divergent (proven: identical 65-tic event
	// traces with "diverging" hashes on the Complex Doom kill storm).
	QWORD StateHash( bool withRng )
	{
		return MCP_StateHash( withRng );
	}

	std::string ActorJson( AActor *mo )
	{
		std::string s = "{\"c\":\"";
		s += ( mo->GetClass() != NULL ) ? mo->GetClass()->TypeName.GetChars() : "?";
		s += "\",\"x\":" + I( (long long)( mo->x >> FRACBITS ) );
		s += ",\"y\":" + I( (long long)( mo->y >> FRACBITS ) );
		s += ",\"z\":" + I( (long long)( mo->z >> FRACBITS ) );
		s += ",\"angle\":" + I( (long long)( mo->angle >> 24 ) ); // ~degrees*256/360; raw hi byte
		s += ",\"health\":" + I( mo->health );
		s += ",\"tid\":" + I( mo->tid );	// [Doruk-Aksoy] So a script's actors can be told apart by their thing ID.
		s += "}";
		return s;
	}

	// [Kaori-Chani] world.skybox's row for one skybox: its class and tid, and whether it is a
	// snapshot mirror, or none.
	SkyboxRow SkyboxRowOf( const ASkyViewpoint *box )
	{
		SkyboxRow row;
		row.present = ( box != NULL );
		row.cls = ( box != NULL ) ? box->GetClass()->TypeName.GetChars() : "";
		row.tid = ( box != NULL ) ? box->tid : 0;
		row.mirror = ( box != NULL ) && (( box->NetworkFlags & NETFL_MIRROR ) != 0 );
		return row;
	}
}

// Anchored right before D_Display in D_DoomLoop: marks the sim|render boundary for the coarse split.
void MCP_RPC_MarkRender()
{
	g_renderMark = PerfClock::now();
	g_haveRenderMark = true;
}

// Anchored in the client's command parse loop: tally RECEIVE bytes for one server command.
void MCP_NetProf_Recv( int svc, int bytes )
{
	if ( svc < 0 || svc >= 256 || bytes <= 0 ) return;
	g_svcRecvBytes[svc] += (unsigned long long)bytes;
	g_svcRecvCount[svc]++;
}

// Anchored right after I_GetAxes in G_BuildTiccmd: if the bridge holds synthetic axis values, stamp
// them over the polled (empty) hardware axes so they drive the ticcmd this tic. No-op otherwise.
void MCP_RPC_OverrideAxes( float *axes )
{
	if ( !g_axisActive || axes == NULL ) return;
	for ( int i = 0; i < NUM_JOYAXIS; ++i ) axes[i] = g_axisOverride[i];
}

bool MCP_HoldsPause()
{
	return g_bridgePaused;
}

// Called at the top of every game tic (anchor in d_net.cpp, before G_Ticker). Fires
// tic-scheduled actions so scenario injection is deterministic -- see sim.cheatat.
void MCP_SimPreTic()
{
	g_ticsThisFrame++; // frame-composition accounting for perf.capture's worst-frame report

	// [Doruk-Aksoy] A step stops at its target here, as the frame's own check let a frame that ran several tics pass it; MCP_RPC_Tick still reports it.
	if ( zx::mcp::ComputeStepHoldsTic( g_stepping, gamestate == GS_LEVEL, level.time, g_stepTarget ) )
	{
		paused = 1;
		g_bridgePaused = true;
	}

	if ( g_pauseAtArmed && gamestate == GS_LEVEL && level.time >= g_pauseAtTic )
	{
		g_pauseAtArmed = false;
		paused = 1;
		g_bridgePaused = true;
	}

	if ( g_cheatAtArmed && gamestate == GS_LEVEL && level.time >= g_cheatAtTic )
	{
		g_cheatAtArmed = false;
		if ( consoleplayer >= 0 && consoleplayer < MAXPLAYERS && playeringame[consoleplayer] )
			cht_DoCheat( &players[consoleplayer], g_cheatAtCheat );
	}
}

// [rc4l] Every frame, beside a tic on the game thread too, while the bridge's poll waits for the handoff.
void MCP_RPC_FrameEnd()
{
	// Perf frame accounting at the top of D_RunFrame, i.e. the end of the frame that just finished.
	{
		PerfClock::time_point now = PerfClock::now();
		if ( g_haveFrameStart && g_perfCapturing )
		{
			double total  = MsSince( g_frameStart, now );
			double render = g_haveRenderMark ? MsSince( g_renderMark, now ) : 0.0;
			double sim    = g_haveRenderMark ? MsSince( g_frameStart, g_renderMark ) : total;
			if ( g_perfWarmup > 0 )
			{
				--g_perfWarmup; // discard warm-up frames (one-time costs after a scene change)
			}
			else
			{
				g_perfTotal.push_back( total );
				g_perfSim.push_back( sim );
				g_perfRender.push_back( render );
				g_perfTics.push_back( g_ticsThisFrame );
				if ( (int)g_perfTotal.size() >= g_perfWant )
				{
					std::string data = "{\"total\":" + PerfSummaryJson( zx::perfstats::ComputeFrameTimeSummary( g_perfTotal ) );
					data += ",\"sim_mean_ms\":" + std::to_string( MeanOf( g_perfSim ) );
					data += ",\"render_mean_ms\":" + std::to_string( MeanOf( g_perfRender ) );
					// Worst-frame composition: the top frames by total time, each split into
					// sim ms / render ms / sim tics run inside the frame -- answers "is the
					// spike a tic train, one huge tic, or a render stall?" directly.
					{
						std::vector<size_t> idx( g_perfTotal.size() );
						for ( size_t k = 0; k < idx.size(); ++k ) idx[k] = k;
						std::partial_sort( idx.begin(), idx.begin() + std::min<size_t>( 8, idx.size() ), idx.end(),
							[]( size_t a, size_t b ) { return g_perfTotal[a] > g_perfTotal[b]; } );
						data += ",\"worst\":[";
						for ( size_t k = 0; k < std::min<size_t>( 8, idx.size() ); ++k )
						{
							if ( k ) data += ",";
							data += "{\"total\":" + std::to_string( g_perfTotal[idx[k]] );
							data += ",\"sim\":" + std::to_string( g_perfSim[idx[k]] );
							data += ",\"render\":" + std::to_string( g_perfRender[idx[k]] );
							data += ",\"tics\":" + I( g_perfTics[idx[k]] ) + "}";
						}
						data += "]";
					}
					data += "}";
					EmitEvent( "perf", data );
					g_perfCapturing = false;
					g_perfTotal.clear(); g_perfSim.clear(); g_perfRender.clear(); g_perfTics.clear(); g_perfTics.clear();
				}
			}
		}
		g_frameStart = now;
		g_ticsThisFrame = 0;
		g_haveFrameStart = true;
		g_haveRenderMark = false;
	}
}

// [Doruk-Aksoy] console.exec's commands that arrived while the engine was starting, run once it is up.
static zx::mcp::HeldCommands s_heldCommands;

void MCP_RPC_Tick()
{
	MCP_HUD_BeginFrame(); // snapshot the frame the engine just drew (for screenshots/HUD reads)

	for ( std::string &text : zx::mcp::ComputeReleaseCommands( s_heldCommands, gamestate == GS_STARTUP ) )
		AddCommandString( const_cast<char *>( text.c_str() ), 0 );

	// Per-tic sim profiler (perf.ticprof): when the armed tic count completes, the per-tic report
	// goes out as a "ticprof" event.
	{
		std::string ticprof;
		if ( MCP_TicProf_ReportReady( ticprof ) )
			EmitEvent( "ticprof", ticprof );
	}

	// Sim event tracer (sim.trace): completion notice once the trace file is written.
	{
		std::string trace;
		if ( MCP_SimTrace_ReportReady( trace ) )
			EmitEvent( "trace", trace );
	}

	// Sampling profiler (perf.sample). Publish the clock first so a sample taken this frame is
	// stamped with the tic it actually belongs to, then drain any finished run.
	MCP_Sample_PublishTic( InLevel() ? level.time : 0 );
	{
		std::string sample;
		if ( MCP_Sample_ReportReady( sample ) )
			EmitEvent( "sample", sample );
	}

	// Drive a scheduled step. Force paused=0 EVERY frame while stepping so the single-player
	// focus-loss auto-pause (S_SetSoundPaused sets paused=-1 on a backgrounded window) can't stall
	// a controlled advance -- the whole point of headless determinism. Refreeze at the target tic.
	if ( g_stepping )
	{
		if ( StepComplete( level.time, g_stepTarget ) )
		{
			paused = 1;
			g_bridgePaused = true;
			g_stepping = false;
			EmitEvent( "stepped", std::string( "{\"leveltime\":" ) + I( level.time ) + "}" );
		}
		else
		{
			paused = 0;
			g_bridgePaused = false;
		}
	}
}

void MCP_RPC_Dispatch( long id, const char *cmdC, const char *argsC )
{
	std::string cmd = cmdC ? cmdC : "";
	std::string args = argsC ? argsC : "{}";

	if ( cmd == "ping" )
	{
		SendOk( id, "{\"pong\":true,\"bridge\":\"2.0.0\"}" );
	}
	else if ( cmd == "capabilities" )
	{
		SendOk( id, "{\"commands\":["
			"\"ping\",\"capabilities\",\"console.exec\","
			"\"sim.tic\",\"sim.hash\",\"sim.seed\",\"sim.pause\",\"sim.resume\",\"sim.step\",\"sim.cheatat\",\"sim.pauseat\",\"browser.refresh\",\"browser.list\",\"browser.add\",\"browser.select\",\"net.hostdiag\",\"net.clients\",\"sim.rngdump\",\"sim.trace\","
			"\"sim.snapshot\",\"sim.restore\",\"state.player\",\"state.actors\",\"input.event\",\"input.axis\",\"input.look\",\"input.windowpoint\","
			"\"perf.capture\",\"perf.ticprof\",\"perf.counters\",\"net.bandwidth\","
			"\"world.sectors\",\"player.setpos\",\"player.camera\",\"player.layers\",\"ui.continue\",\"perf.sample\",\"world.actors\",\"world.sectorstate\",\"world.sidestate\",\"world.linestate\",\"world.translation\",\"world.particles\",\"world.quakes\",\"net.state\",\"view.angle\""
			// [Kaori-Chani] And the camera textures' cameras.
			",\"world.cameratextures\""
			// [Kaori-Chani] And the live thinkers by class.
			",\"world.thinkers\""
			// [Kaori-Chani] And the default skybox.
			",\"world.skybox\""
			// [Doruk-Aksoy] And the sector and line portal tables.
			",\"world.portals\""
			// [Kaori-Chani] And the frames that drew a player.
			",\"player.shown\""
			// [MGOOOOOO] And acsprofile's counts, split by caller.
			",\"perf.acsprofile\""
			"],\"events\":[\"out\",\"stepped\",\"perf\",\"ticprof\",\"trace\"]}" );
	}
	else if ( cmd == "console.exec" )
	{
		std::string text;
		if ( !GetStr( args, "text", text ) || text.empty() )
		{
			SendErr( id, "console.exec requires args.text" );
			return;
		}
		// [Doruk-Aksoy] Held while the engine starts, as after a wad_reload restart, and run in order once it is up (MCP_RPC_Tick).
		if ( zx::mcp::ComputeHoldCommand( s_heldCommands, text, gamestate == GS_STARTUP ) )
		{
			SendOk( id, "{\"executed\":false,\"held\":true}" );
			return;
		}
		AddCommandString( const_cast<char *>( text.c_str() ), 0 );
		SendOk( id, "{\"executed\":true}" );
	}
	else if ( cmd == "sim.tic" )
	{
		std::string body = "{\"gametic\":" + I( gametic );
		body += ",\"leveltime\":" + I( level.time );
		body += ",\"gamestate\":" + I( (int)gamestate );
		body += ",\"inlevel\":" + B( InLevel() );
		// [rc4l] Which map, so a map change is seen arriving where it was sent.
		body += ",\"map\":\"" + zx::json::ComputeJsonEscape( level.MapName.GetChars() ) + "\"";
		// [rc4l] The level's effective compat flags (the cvars with MAPINFO, COMPLVL and the per-map table applied), for compat parity tests.
		body += ",\"compatflags\":" + I( i_compatflags ) + ",\"compatflags2\":" + I( i_compatflags2 );
		// [Doruk-Aksoy] The level's monster count, which compat_nocountlost changes.
		body += ",\"totalmonsters\":" + I( level.total_monsters );
		// [Doruk-Aksoy] The secrets found, which a netgame's server sends with each secret.
		body += ",\"foundsecrets\":" + I( level.found_secrets );
		// [Doruk-Aksoy] The level's kills and each player's own tally (-1 for an empty slot), which a netgame's server owns and sends.
		body += ",\"killedmonsters\":" + I( level.killed_monsters ) + ",\"killcounts\":[";
		for ( int p = 0; p < MAXPLAYERS; ++p )
			body += std::string( p ? "," : "" ) + I( playeringame[p] ? players[p].killcount : -1 );
		body += "]";
		// [Doruk-Aksoy] The map's MAPINFO brightfog (-1 when it leaves it to the player) and the one in effect, for MAPINFO parity tests.
		body += ",\"mapbrightfog\":" + I( glset.map_brightfog ) + ",\"brightfog\":" + B( glset.brightfog );
		// [Doruk-Aksoy] The walk and run moves the player sends, which GAMEINFO's normforwardmove and normsidemove set (features/gameinfo-movespeed).
		body += ",\"forwardmove\":[" + I( (int)forwardmove[0] ) + "," + I( (int)forwardmove[1] ) + "],\"sidemove\":[" + I( (int)sidemove[0] ) + "," + I( (int)sidemove[1] ) + "]";
		// [rc4l] The level's name and the title the automap draws, for MAPINFO and UMAPINFO parity tests.
		FString title;
		ST_FormatMapName( title );
		body += ",\"levelname\":\"" + zx::json::ComputeJsonEscape( level.LevelName.GetChars() ) + "\"";
		body += ",\"maptitle\":\"" + zx::json::ComputeJsonEscape( title.GetChars() ) + "\"";
		body += ",\"paused\":" + I( paused ) + "}";
		SendOk( id, body );
	}
	else if ( cmd == "view.angle" )
	{
		// [rc4l] The angles the last frame was drawn from and how far into its tic, to see whether a turn is interpolated between tics.
		std::string body = "{\"gametic\":" + I( gametic );
		body += ",\"frac\":" + std::to_string( FIXED2DBL( r_TicFrac ));
		body += ",\"yaw\":" + std::to_string( (double)viewangle * ( 360.0 / 4294967296.0 ));
		body += ",\"pitch\":" + std::to_string( (double)viewpitch * ( 360.0 / 4294967296.0 ));
		// [Doruk-Aksoy] And the roll the camera and its view roll turn it by, before quakes.
		body += ",\"roll\":" + std::to_string( (double)viewroll * ( 360.0 / 4294967296.0 ));
		// [MGOOOOOO] Where the view stands across the map, its z being player.camera's viewz, and whether the listener hears upside down (features/reverse-gravity).
		body += ",\"viewx\":" + std::to_string( FIXED2DBL( viewx )) + ",\"viewy\":" + std::to_string( FIXED2DBL( viewy ));
		body += std::string( ",\"listenerUpsideDown\":" ) + ( S_ListenerUpsideDown( ) ? "true" : "false" ) + "}";
		SendOk( id, body );
	}
	else if ( cmd == "sim.hash" )
	{
		std::string scope;
		GetStr( args, "scope", scope );
		std::string body = "{\"leveltime\":" + I( level.time );
		body += ",\"hash\":\"" + I( (long long)StateHash( scope != "world" ) ) + "\"}"; // string to survive 64-bit in JSON
		SendOk( id, body );
	}
	else if ( cmd == "sim.seed" )
	{
		std::string op;
		GetStr( args, "op", op );
		if ( op == "set" )
		{
			long v = 0;
			if ( !GetInt( args, "value", v ) ) { SendErr( id, "sim.seed set requires args.value" ); return; }
			rngseed = (DWORD)v;
			FRandom::StaticClearRandom(); // re-seed every RNG from the new base
		}
		SendOk( id, std::string( "{\"rngseed\":" ) + I( (long long)(unsigned long)rngseed ) + "}" );
	}
	else if ( cmd == "sim.pause" )
	{
		if ( IsNetInstance() ) { SendErr( id, "pause unsupported in a netgame (server/client sim runs on network tics, not the local paused flag)" ); return; }
		// [rc4l] Honour args.on, because {"on":false} meaning "pause" is a trap.
		//
		// sim.pause used to set paused=1 whatever it was handed, on the reasoning that sim.resume is
		// the other half of the pair. But a caller that writes {"on":false} is plainly asking to
		// UNPAUSE, and got the opposite plus a cheerful {"paused":1} confirming it. Nothing errors,
		// the level clock simply stops -- and a frozen sim is exactly the state in which dynamic
		// lights and moving sectors read as "no difference", so it silently invalidates whatever was
		// being measured. Cost an hour of a profiling session before it was noticed.
		bool on = true;
		GetBool( args, "on", on );
		paused = on ? 1 : 0;
		g_bridgePaused = on;
		if ( !paused ) g_stepping = false;
		SendOk( id, paused ? "{\"paused\":1}" : "{\"paused\":0}" );
	}
	else if ( cmd == "sim.resume" )
	{
		if ( IsNetInstance() ) { SendErr( id, "resume unsupported in a netgame (nothing to unpause -- the net sim was never frozen)" ); return; }
		paused = 0;
		g_bridgePaused = false;
		g_stepping = false;
		SendOk( id, "{\"paused\":0}" );
	}
	else if ( cmd == "sim.step" )
	{
		if ( IsNetInstance() ) { SendErr( id, "step unsupported in a netgame (deterministic stepping is single-player only)" ); return; }
		long tics = 1;
		GetInt( args, "tics", tics );
		g_stepTarget = StepTarget( level.time, (int)tics );
		g_stepping = true;
		paused = 0; // let the world advance; MCP_RPC_Tick refreezes at the target and emits "stepped"
		g_bridgePaused = false;
		SendOk( id, std::string( "{\"target\":" ) + I( g_stepTarget ) + "}" );
	}
	else if ( cmd == "sim.trace" )
	{
		// Arm the sim event tracer: every damage/kill/spawn for the next `tics` tics is
		// recorded and written to args.path when done (a "trace" event reports completion).
		// Diff two runs' files to find the exact event that shifts between them.
		long tics = 35;
		std::string path;
		GetInt( args, "tics", tics );
		// [MGOOOOOO] args.journal adds each actor's looks and end and each hit's outcome (mcp_simtrace.cpp).
		bool journal = false;
		GetBool( args, "journal", journal );
		if ( !GetStr( args, "path", path ) || path.empty() ) { SendErr( id, "sim.trace requires args.path" ); return; }
		MCP_SimTrace_Arm( (int)tics, path.c_str(), journal );
		SendOk( id, std::string( "{\"tracing\":true,\"tics\":" ) + I( tics ) + ",\"journal\":" + ( journal ? "true" : "false" ) + "}" );
	}
	else if ( cmd == "sim.rngdump" )
	{
		// Every FRandom stream's (name CRC, index, first state word). Diff two runs at the
		// same tic to name the exact subsystem whose RNG stream diverged first.
		std::string body = "{\"rngs\":[";
		struct Ctx { std::string *out; bool first; } ctx = { &body, true };
		FRandom::StaticEnumStates( []( DWORD crc, unsigned int idx, DWORD u0, void *vctx )
		{
			Ctx *c = (Ctx *)vctx;
			if ( !c->first ) *c->out += ",";
			c->first = false;
			*c->out += "{\"c\":" + I( (long long)crc ) + ",\"i\":" + I( (long long)idx ) + ",\"u\":" + I( (long long)u0 ) + "}";
		}, &ctx );
		body += "],\"leveltime\":" + I( level.time ) + "}";
		SendOk( id, body );
	}
	else if ( cmd == "browser.refresh" )
	{
		// Ask both halves of the browser: the LAN broadcast and the federated registry. A
		// driver polls browser.list afterwards until the replies land.
		BROWSER_RefreshListedServers();
		BROWSER_QueryServerRegistry();
		SendOk( id, "{\"refreshing\":true}" );
	}
	else if ( cmd == "browser.list" )
	{
		// The browser's current server list as data, including the two things the console dump
		// leaves out: whether the entry arrived by LAN broadcast, and the country the registry
		// (or the server) reported for it. Those are exactly what an end-to-end check of
		// "does my server appear, and does it appear the right way" has to assert on.
		std::string body = "{\"servers\":[";
		int n = 0;
		for ( ULONG i = 0; i < MAX_BROWSER_SERVERS; ++i )
		{
			if ( !BROWSER_IsActive( i ) )
				continue;
			if ( n ) body += ",";
			const std::string name = zx::json::ComputeJsonEscape( BROWSER_GetHostName( i ) ? BROWSER_GetHostName( i ) : "" );
			const std::string addr = zx::json::ComputeJsonEscape( BROWSER_GetAddress( i ).ToString() );
			const std::string country = zx::json::ComputeJsonEscape( BROWSER_GetCountryCode( i ) ? BROWSER_GetCountryCode( i ) : "" );
			body += "{\"name\":\"" + name + "\",\"address\":\"" + addr + "\"";
			body += ",\"lan\":" + B( BROWSER_IsLAN( i ) );
			// The reported code is blank whenever a server's own lookup failed (it sends XIP), and
			// the browser then resolves the flag from the address itself. Report both: the claim
			// and the flag actually drawn, or an assertion tests the wrong one.
			const char *fromindex = NETWORK_GetCountryCodeFromIndex( BROWSER_GetCountryIndex( i ), true );
			const std::string flag = zx::json::ComputeJsonEscape( fromindex ? fromindex : "" );
			body += ",\"country\":\"" + country + "\"";
			body += ",\"flag\":\"" + flag + "\"";
			body += ",\"countryIndex\":" + I( (long long)BROWSER_GetCountryIndex( i ) );
			// [rc4l] Whether a PLAYER would see this row, since asserting on what the browser holds
			// would miss the collapse entirely.
			body += ",\"listed\":" + B( BROWSER_IsListable( i ) );
			body += ",\"players\":" + I( BROWSER_GetNumPlayers( i ) );
			// [rc4l] Where the server serves its own files, which a join falls back to when no mirror has them.
			body += ",\"download\":\"" + zx::json::ComputeJsonEscape( BROWSER_GetDirectDownloadURL( i ).GetChars() ) + "\"";
			body += ",\"ping\":" + I( BROWSER_GetPing( i ) ) + "}";
			++n;
		}
		body += "],\"count\":" + I( n ) + "}";
		SendOk( id, body );
	}
	else if ( cmd == "browser.add" || cmd == "browser.select" )
	{
		// [rc4l] A server by address, as Continue probes one: add adds and queries it, select makes it the one fua_join_selected_server joins.
		std::string address;
		NETADDRESS_s Address;
		if ( !GetStr( args, "address", address ) || !Address.LoadFromString( address.c_str() ) ) { SendErr( id, cmd + " requires args.address, host:port" ); return; }
		if ( cmd == "browser.add" )
			BROWSER_AddServerToList( Address );
		const LONG lSlot = BROWSER_GetListIDByAddress( Address );
		if ( lSlot < 0 ) { SendErr( id, "no browser row for " + address ); return; }
		if ( cmd == "browser.add" )
			BROWSER_RecheckServer( (ULONG)lSlot );
		else
			BROWSER_SetSelectedServer( lSlot );
		SendOk( id, "{\"slot\":" + I( (long long)lSlot ) + "}" );
	}
	else if ( cmd == "net.clients" )
	{
		// [rc4l] How many peers actually got in, which is the only signal a connection that never
		// happened cannot produce.
		if ( !zx::net::IsServer() ) { SendErr( id, "net.clients requires a server" ); return; }
		std::string body = "{\"connected\":" + I( (long long)SERVER_CalcNumConnectedClients() );
		body += ",\"players\":" + I( (long long)SERVER_CountPlayers( false ) ) + "}";
		SendOk( id, body );
	}
	else if ( cmd == "ui.continue" )
	{
		// [rc4l] What the Continue button is doing, so an E2E can assert on the decision rather than
		// on pixels. Reports the record and whether the button is on the bar, which are separate
		// facts: a perfectly good record is still hidden while a game is running.
		std::string kind = "none";
		if ( zx::Continue_RecordKind( ) == 1 ) kind = "single";
		else if ( zx::Continue_RecordKind( ) == 2 ) kind = "server";
		// [rc4l] Hosted was missing, so a perfectly good hosted record read back as "none" and every
		// question asked of this surface about one started from a false answer.
		else if ( zx::Continue_RecordKind( ) == 3 ) kind = "hosted";

		const std::string escaped = zx::json::ComputeJsonEscape( zx::Continue_RecordTarget( ) );
		const std::string tip = zx::json::ComputeJsonEscape( zx::Continue_Tooltip( ) );

		std::string body = "{\"shown\":" + B( zx::Continue_IsShown( ) );
		body += ",\"kind\":\"" + kind + "\"";
		body += ",\"target\":\"" + escaped + "\"";
		body += ",\"tooltip\":\"" + tip + "\"";
		body += ",\"saveExists\":" + B( zx::Continue_DebugSaveExists( ) );
		body += ",\"saveVersion\":" + I( (long long)zx::Continue_DebugSaveVersion( ) );
		body += ",\"minSaveVersion\":" + I( (long long)MINSAVEVER );
		body += ",\"busy\":" + B( zx::Continue_DebugBusy( ) );
		body += ",\"probe\":" + I( (long long)zx::Continue_DebugProbe( ) );
		body += ",\"probeSlot\":" + I( (long long)zx::Continue_DebugProbeSlot( ) );
		// [rc4l] Which copy of the engine is answering. Records are per instance, so a test that
		// writes one in instance 1 and reads in instance 2 sees an empty answer that looks exactly
		// like a bug in the feature.
		body += ",\"instance\":" + I( (long long)zx::Identity_Instance( ) );
		body += ",\"departCalls\":" + I( (long long)zx::Continue_DebugDepartCalls( ) );
		body += ",\"departReturns\":" + I( (long long)zx::Continue_DebugDepartReturns( ) );
		body += ",\"returnPending\":" + B( zx::Continue_DebugReturnPending( ) );
		body += "}";
		SendOk( id, body );
	}
	else if ( cmd == "net.hostdiag" )
	{
		// [rc4l] The machine-readable half of fua_hostdiag, so a reachability check can be asserted on
		// rather than eyeballed.
		std::string body = "{\"hosting\":" + B( zx::net::IsServer() );
		body += ",\"port\":" + I( (long long)NETWORK_GetLocalPort() );

		bool registryReplied = false;
		if ( zx::net::IsServer() )
		{
			body += ",\"families\":{";
			for ( int fam = 0; fam < 2; ++fam )
			{
				const zx::ListingProof proof = SERVER_SERVERREGISTRY_GetListingProof( fam == 1 );
				const bool verified = ( proof.state == zx::ListingState::ListedVerified );
				const bool possible = ( fam == 0 ) || SERVER_SERVERREGISTRY_HasV6Registry();
				registryReplied = registryReplied || verified;

				const std::string describe = zx::json::ComputeJsonEscape( zx::DescribeListing( proof.state ) );

				body += std::string( fam ? ",\"ipv6\":{" : "\"ipv4\":{" );
				// [rc4l] False means this family has nowhere to announce to, so an absent listing is
				// expected rather than a fault.
				body += "\"possible\":" + B( possible );
				body += ",\"state\":\"" + std::string( HostDiagStateToken( proof.state ) ) + "\"";
				body += ",\"verified\":" + B( verified );
				body += ",\"secondsSinceVerified\":" + I( proof.secondsSinceVerified );
				// [rc4l] Nothing to attend to when the family was never possible.
				body += ",\"needsAttention\":" + B( possible && zx::ListingNeedsAttention( proof.state ) );
				body += ",\"describe\":\"" + describe + "\"}";
			}
			body += "}";
		}

		// [rc4l] `reachable` is null because the verification arrives through the mapping our own
		// announce opened, so it proves nothing about anyone else reaching us.
		body += ",\"registryReplied\":" + B( registryReplied );
		body += ",\"reachable\":null";
		body += ",\"reachableNote\":\"the registry's reply arrives through the NAT mapping our own announce opened, so it does not prove strangers can reach us\"";
		body += "}";
		SendOk( id, body );
	}
	else if ( cmd == "sim.pauseat" )
	{
		// Freeze the sim at an exact leveltime (see g_pauseAtArmed above).
		if ( IsNetInstance() ) { SendErr( id, "pauseat unsupported in a netgame" ); return; }
		long tic = -1;
		GetInt( args, "tic", tic );
		if ( tic < 0 ) { SendErr( id, "sim.pauseat requires args.tic" ); return; }
		g_pauseAtTic = (int)tic;
		g_pauseAtArmed = true;
		SendOk( id, std::string( "{\"scheduled\":true,\"tic\":" ) + I( tic ) + "}" );
	}
	else if ( cmd == "sim.cheatat" )
	{
		// Schedule a cheat to run at an exact leveltime, bypassing the net-command stream.
		// Console cheats (kill monsters = cheat 19/CHT_MASSACRE) land in the demo stream at a
		// wall-clock-dependent maketic, so the tic they execute on jitters between runs --
		// which breaks cross-binary lockstep determinism gates. This calls cht_DoCheat
		// directly at the start of the scheduled tic: same tic, every run, every binary.
		if ( IsNetInstance() ) { SendErr( id, "cheatat unsupported in a netgame" ); return; }
		long tic = -1, cheat = -1;
		GetInt( args, "tic", tic );
		GetInt( args, "cheat", cheat );
		if ( tic < 0 || cheat < 0 ) { SendErr( id, "sim.cheatat requires args.tic and args.cheat (CHT_* id; massacre is 19)" ); return; }
		g_cheatAtTic = (int)tic;
		g_cheatAtCheat = (int)cheat;
		g_cheatAtArmed = true;
		SendOk( id, std::string( "{\"scheduled\":true,\"tic\":" ) + I( tic ) + ",\"cheat\":" + I( cheat ) + "}" );
	}
	else if ( cmd == "sim.snapshot" )
	{
		long slot = 0;
		GetInt( args, "slot", slot );
		FString path = G_BuildSaveName( "fua_mcp_snap", (int)slot );
		G_SaveGame( path.GetChars(), "mcp snapshot" ); // deferred: runs at the next G_Ticker
		const std::string esc = zx::json::ComputeJsonEscape( path.GetChars() );
		SendOk( id, std::string( "{\"slot\":" ) + I( slot ) + ",\"path\":\"" + esc + "\",\"scheduled\":true}" );
	}
	else if ( cmd == "sim.restore" )
	{
		long slot = 0;
		GetInt( args, "slot", slot );
		FString path = G_BuildSaveName( "fua_mcp_snap", (int)slot );
		G_LoadGame( path.GetChars(), true );
		const std::string esc = zx::json::ComputeJsonEscape( path.GetChars() );
		SendOk( id, std::string( "{\"slot\":" ) + I( slot ) + ",\"path\":\"" + esc + "\",\"scheduled\":true}" );
	}
	else if ( cmd == "state.player" )
	{
		AActor *mo = ( consoleplayer >= 0 && consoleplayer < MAXPLAYERS ) ? players[consoleplayer].mo : NULL;
		if ( mo == NULL ) { SendErr( id, "no console player pawn" ); return; }
		SendOk( id, ActorJson( mo ) );
	}
	else if ( cmd == "state.actors" )
	{
		long limit = 256;
		GetInt( args, "limit", limit );
		std::string body = "{\"actors\":[";
		int n = 0;
		if ( InLevel() )
		{
			TThinkerIterator<AActor> it;
			AActor *mo;
			while ( ( mo = it.Next() ) != NULL && n < limit )
			{
				if ( n ) body += ",";
				body += ActorJson( mo );
				++n;
			}
			// [Kaori-Chani] A snapshot client's mirrors standing in for actors, never walked.
			unsigned int snapId = 0;
			for ( unsigned int k = 0; k < zx::netsnapshot::MirrorCount() && n < limit; ++k )
			{
				if ( ( mo = zx::netsnapshot::StandingMirrorAt( k, snapId ) ) == NULL ) continue;
				if ( n ) body += ",";
				body += ActorJson( mo );
				++n;
			}
		}
		body += "],\"count\":" + I( n ) + "}";
		SendOk( id, body );
	}
	else if ( cmd == "world.actors" )
	{
		// [rc4l] The synced actors by network id (args netid, limit, players, all for client-only ones too, owned for carried inventory too), to compare one instance's world with another's.
		long limit = 1024, netid = -1;
		bool onlyPlayers = false, all = false, owned = false, allMirrors = false;
		GetInt( args, "limit", limit );
		GetInt( args, "netid", netid );
		GetBool( args, "players", onlyPlayers );
		GetBool( args, "all", all );
		GetBool( args, "owned", owned );
		// [Doruk-Aksoy] mirrors: every snapshot mirror too, beside the legacy copy that holds its id below level 3.
		GetBool( args, "mirrors", allMirrors );
		// [Doruk-Aksoy] members: the members a { } block writes and no other field lists.
		bool members = false;
		GetBool( args, "members", members );
		std::vector<zx::mcp::WorldActorRow> rows;
		// [Kaori-Chani] The view a client draws from, for each row's view alpha; a server has none.
		const AActor *viewCamera = ( !zx::net::IsServer() && consoleplayer >= 0
			&& consoleplayer < MAXPLAYERS ) ? players[consoleplayer].camera : NULL;
		// [Doruk-Aksoy] One actor's row under `id`, its player `playerNum`, a mirror marked.
		auto take = [&]( AActor *mo, unsigned id, int playerNum, bool mirror )
		{
				zx::mcp::WorldActorRow r;
				r.netId = id;
				r.mirror = mirror;
				r.dormant = ( mo->flags2 & MF2_DORMANT ) != 0;
				// [Kaori-Chani] Sticky's chain, as ghost_InChain reads it.
				r.stuck = mo->Ext().StuckCount;
				r.rides = (AActor *)mo->Ext().StickHost != NULL;
				// [Kaori-Chani] Its groups and tag, which a level-3 mirror takes from its props.
				r.thruBits = mo->ThruBits;
				r.hasTag = mo->Ext().Tag != NULL;
				r.tag = r.hasTag ? mo->GetTag() : "";
				r.cls = ( mo->GetClass() != NULL ) ? mo->GetClass()->TypeName.GetChars() : "?";
				r.x = FIXED2DBL( mo->x ); r.y = FIXED2DBL( mo->y ); r.z = FIXED2DBL( mo->z );
				r.prevX = FIXED2DBL( mo->PrevX ); r.prevY = FIXED2DBL( mo->PrevY ); r.prevZ = FIXED2DBL( mo->PrevZ );
				r.radius = FIXED2DBL( mo->radius ); r.height = FIXED2DBL( mo->height );
				r.floorZ = FIXED2DBL( mo->floorz ); r.floorClip = FIXED2DBL( mo->floorclip );
				r.velX = FIXED2DBL( mo->velx ); r.velY = FIXED2DBL( mo->vely ); r.velZ = FIXED2DBL( mo->velz );
				r.angle = (double)mo->angle * ( 360.0 / 4294967296.0 );
				r.prevAngle = (double)mo->PrevAngle * ( 360.0 / 4294967296.0 );
				r.health = mo->health;
				r.tid = mo->tid;
				r.player = playerNum;
				r.scaleX = FIXED2DBL( mo->scaleX ); r.scaleY = FIXED2DBL( mo->scaleY );
				int drawnSprite = mo->sprite;
				fixed_t drawnScaleX = mo->scaleX, drawnScaleY = mo->scaleY;
				if ( mo->player != NULL ) P_CheckPlayerSprite( mo, drawnSprite, drawnScaleX, drawnScaleY );
				r.drawnScaleX = FIXED2DBL( drawnScaleX ); r.drawnScaleY = FIXED2DBL( drawnScaleY );
				r.translation = mo->Translation;
				r.renderFlags = mo->renderflags;
				r.renderFlags2 = mo->renderflags2;
				r.alpha = FIXED2DBL( mo->alpha );
				r.style = mo->RenderStyle.AsDWORD;
				r.flags = mo->flags; r.flags8 = mo->flags8; r.bounceFlags = mo->BounceFlags;
				// [Doruk-Aksoy] A_SpriteOffset's shift and the view angles, pitch read signed.
				r.spriteOffsetX = mo->Ext().SpriteOffsetX; r.spriteOffsetY = mo->Ext().SpriteOffsetY;
				r.viewYaw = (double)(angle_t)mo->Ext().ViewYaw * ( 360.0 / 4294967296.0 ); r.viewPitch = (double)mo->Ext().ViewPitch * ( 360.0 / 4294967296.0 ); r.viewRoll = (double)(angle_t)mo->Ext().ViewRoll * ( 360.0 / 4294967296.0 );
				r.spriteAngle = mo->Ext().SpriteAngle; r.spriteRotation = mo->Ext().SpriteRotation;
				r.turned = zx::reversegravity::HalfTurned( mo );
				r.visibleStartAngle = mo->Ext().VisibleStartAngle; r.visibleEndAngle = mo->Ext().VisibleEndAngle; r.visibleStartPitch = mo->Ext().VisibleStartPitch; r.visibleEndPitch = mo->Ext().VisibleEndPitch;
				if ( (unsigned)mo->sprite < sprites.Size() ) r.sprite = std::string( sprites[mo->sprite].name, 4 ) + (char)( 'A' + mo->frame );
				// [Kaori-Chani] Its material and own uniforms' mask, which the props carry.
				r.material = zx::actormaterials::MaterialName( mo->fua_material - 1 );
				// [Doruk-Aksoy] What A_ChangeModel changed of it (features/change-model).
				r.models = zx::changemodel::SpecText( mo );
				unsigned uniSet = 0;
				float uniValues[zx::actormaterials::kActorUniformVec4s][4];
				zx::actormaterials::ActorUniforms( mo, uniSet, uniValues );
				r.ownUniforms = uniSet;
				r.stencil = mo->Ext().fillcolor & 0xFFFFFF;
				r.gravity = FIXED2DBL( mo->gravity );
				r.roll = (double)(int)mo->roll * ( 360.0 / 4294967296.0 );
				const fixed_t viewAlpha = zx::sticky::ViewerAlpha( mo, viewCamera );
				r.viewAlpha = FIXED2DBL( viewAlpha );
				// [Kaori-Chani] Where a flagged actor's looks start this tic, by its record's rule.
				r.hasFrom = zx::decorateuzdoom::ComputeKeepsShownStart( mo->renderflags,
					mo->renderflags2 );
				if ( r.hasFrom )
				{
					const zx::decorateuzdoom::ShownStarts from = zx::decorateuzdoom::ShownStartsOf(
						*mo, drawnScaleX, drawnScaleY, viewAlpha );
					const double degrees = 360.0 / 4294967296.0;
					r.pitch = (double)(int32_t)(uint32_t)mo->pitch.Raw() * degrees;
					r.fromAngle = (double)mo->PrevAngle * degrees;
					r.fromPitch = (double)(int32_t)(uint32_t)from.pitch * degrees;
					r.fromRoll = (double)(int)mo->PrevRoll * degrees;
					r.fromScaleX = from.scaleX / 65536.0; r.fromScaleY = from.scaleY / 65536.0;
					r.fromAlpha = from.alpha / 65536.0;
				}
				// [Doruk-Aksoy] A dynamic light's own colour, sizes, type and spot (features/attach-light's tests read them).
				if ( mo->IsKindOf( RUNTIME_CLASS( ADynamicLight )))
				{
					const ADynamicLight *dl = static_cast<const ADynamicLight *>( mo );
					r.light.set = true;
					r.light.red = dl->args[LIGHT_RED]; r.light.green = dl->args[LIGHT_GREEN]; r.light.blue = dl->args[LIGHT_BLUE];
					r.light.size1 = dl->m_intensity[0]; r.light.size2 = dl->m_intensity[1];
					r.light.type = dl->lighttype;
					r.light.spot = dl->IsSpot();
					r.light.spotPitchSet = dl->spotPitchSet;
					r.light.spotPitch = dl->spotPitch;
				}
				if ( members )
				{
					r.members.set = true;
					r.members.speed = FIXED2DBL( mo->Speed ); r.members.friction = FIXED2DBL( mo->Friction );
					r.members.maxStepHeight = FIXED2DBL( mo->MaxStepHeight ); r.members.maxDropOffHeight = FIXED2DBL( mo->MaxDropOffHeight );
					r.members.bounceFactor = FIXED2DBL( mo->Ext().bouncefactor ); r.members.wallBounceFactor = FIXED2DBL( mo->Ext().wallbouncefactor );
					r.members.special = mo->special; r.members.reactionTime = mo->reactiontime;
					for ( int i = 0; i < 5; ++i ) r.members.args[i] = mo->args[i];
				}
				rows.push_back( r );
		};
		if ( InLevel() )
		{
			TThinkerIterator<AActor> it;
			AActor *mo;
			while ( ( mo = it.Next() ) != NULL )
			{
				if ( !all && mo->NetID == 0 ) continue;
				if ( netid >= 0 && mo->NetID != (unsigned)netid ) continue;
				if ( onlyPlayers && mo->player == NULL ) continue;
				// [rc4l] Inventory a player carries is in no place, and only the server gives it a network id.
				if ( !owned && mo->IsKindOf( RUNTIME_CLASS( AInventory )) && static_cast<AInventory *>( mo )->Owner != NULL ) continue;
				take( mo, mo->NetID, ( mo->player != NULL ) ? (int)( mo->player - players ) : -1, false );
			}
			// [Doruk-Aksoy] A snapshot client's mirrors sit in STAT_INFO with NetID 0, where the walk above never looks: each listed under its snapshot id, the server's NetID.
			for ( unsigned int k = 0; k < zx::netsnapshot::MirrorCount(); k++ )
			{
				unsigned int id = 0;
				AActor *m = zx::netsnapshot::MirrorAt( k, id );
				if ( m == NULL || ( netid >= 0 && id != (unsigned)netid ) ) continue;
				AActor *legacy = g_ActorNetIDList.findPointerByID( (unsigned short)id );
				if ( !zx::mcp::ComputeListsMirror( legacy != NULL && legacy != m, allMirrors ) ) continue;
				const int playerNum = zx::netsnapshot::MirrorPlayerNum( m );
				if ( onlyPlayers && playerNum < 0 ) continue;
				take( m, id, playerNum, true );
			}
		}
		zx::mcp::ComputeSortActorRows( rows );
		std::string body = "{\"tic\":" + I( gametic ) + ",\"actors\":[";
		const size_t n = std::min( rows.size(), (size_t)( limit > 0 ? limit : 0 ));
		for ( size_t k = 0; k < n; k++ ) body += ( k ? "," : "" ) + zx::mcp::ComputeWorldActorJson( rows[k] );
		body += "],\"count\":" + I( (long long)n ) + ",\"total\":" + I( (long long)rows.size() ) + "}";
		SendOk( id, body );
	}
	else if ( cmd == "world.sectorstate" || cmd == "world.sidestate" || cmd == "world.linestate" )
	{
		// [rc4l] Each sector's, sidedef's or line's look as a netgame syncs it (args first, count), to compare a client's map with its server's.
		long first = 0, count = -1;
		GetInt( args, "first", first );
		GetInt( args, "count", count );
		bool offsets = false;	// [Doruk-Aksoy] texture offsets, left out unless asked since scrollers move them on each machine's own clock
		GetBool( args, "offsets", offsets );
		const bool sectorsWanted = cmd == "world.sectorstate";
		const bool linesWanted = cmd == "world.linestate";
		const int total = !InLevel() ? 0 : ( sectorsWanted ? numsectors : linesWanted ? numlines : numsides );
		int b = 0, e = 0;
		zx::mcp::ComputePageRange( total, first, count, b, e );
		auto textureName = []( FTextureID tex ) { FTexture *ft = TexMan[tex]; return std::string( ft ? ft->Name.GetChars() : "" ); };
		std::string body = "{\"tic\":" + I( gametic ) + ",\"total\":" + I( total ) + ( sectorsWanted ? ",\"sectors\":[" : linesWanted ? ",\"lines\":[" : ",\"sides\":[" );
		for ( int i = b; i < e; i++ )
		{
			if ( i > b ) body += ",";
			if ( sectorsWanted )
			{
				const sector_t &s = sectors[i];
				zx::mcp::SectorStateRow r;
				r.index = i;
				r.floor = FIXED2DBL( s.CenterFloor( ));
				r.ceiling = FIXED2DBL( s.CenterCeiling( ));
				r.light = s.lightlevel;
				r.color = s.ColorMap != NULL ? (unsigned)s.ColorMap->Color.d : 0;
				r.fade = s.ColorMap != NULL ? (unsigned)s.ColorMap->Fade.d : 0;
				r.desaturation = s.ColorMap != NULL ? s.ColorMap->Desaturate : 0;
				r.floorTex = textureName( s.GetTexture( sector_t::floor ));
				r.ceilingTex = textureName( s.GetTexture( sector_t::ceiling ));
				r.gravity = s.gravity;
				r.friction = FIXED2DBL( s.friction );
				r.special = s.special;
				r.damageAmount = s.damage.amount;
				r.damageInterval = s.damage.interval;
				r.damageLeak = s.damage.leak;
				r.damageFlags = s.damage.flags;
				r.damageType = s.damage.type.GetChars( );
				r.glowFloorColor = s.planes[sector_t::floor].GlowColor;
				r.glowFloorHeight = s.planes[sector_t::floor].GlowHeight;
				r.glowCeilingColor = s.planes[sector_t::ceiling].GlowColor;
				r.glowCeilingHeight = s.planes[sector_t::ceiling].GlowHeight;
				r.fogDensity = s.FogDensity;
				r.reverb = ( s.ZoneNumber < numzones && zones[s.ZoneNumber].Environment != NULL ) ? zones[s.ZoneNumber].Environment->ID : 0;
				r.healthFloor = s.healthfloor;
				r.healthCeiling = s.healthceiling;
				r.health3d = s.health3d;
				r.reflectFloor = s.reflect[sector_t::floor];
				r.reflectCeiling = s.reflect[sector_t::ceiling];
				r.xScaleFloor = FIXED2DBL( s.GetXScale( sector_t::floor ));
				r.yScaleFloor = FIXED2DBL( s.GetYScale( sector_t::floor ));
				r.xScaleCeiling = FIXED2DBL( s.GetXScale( sector_t::ceiling ));
				r.yScaleCeiling = FIXED2DBL( s.GetYScale( sector_t::ceiling ));
				r.angleFloor = s.GetAngle( sector_t::floor, false ) * ( 360.0 / 4294967296.0 );
				r.angleCeiling = s.GetAngle( sector_t::ceiling, false ) * ( 360.0 / 4294967296.0 );
				for ( unsigned k = 0; k < s.e->XFloor.lightlist.Size( ); k++ )
					r.lightTops.push_back( FIXED2DBL( s.e->XFloor.lightlist[k].plane.ZatPoint( s.soundorg[0], s.soundorg[1] )));
				r.offsets = offsets;
				for ( int pos = 0; pos < 2; pos++ )
				{
					r.planeOffsets[pos * 2] = FIXED2DBL( s.GetXOffset( pos ));
					r.planeOffsets[pos * 2 + 1] = FIXED2DBL( s.GetYOffset( pos, false ));
				}
				body += zx::mcp::ComputeSectorStateJson( r );
			}
			else if ( linesWanted )
			{
				zx::mcp::LineStateRow r;
				r.index = i;
				r.alpha = FIXED2DBL( lines[i].Alpha );
				r.flags = lines[i].flags & zx::netprotocol::kClientLineFlags;
				r.automapStyle = lines[i].automapstyle;
				r.mapped = ( lines[i].flags & ML_MAPPED ) != 0;
				r.health = lines[i].health;
				r.portalDestination = P_LinePortalDestination( &lines[i] );
				body += zx::mcp::ComputeLineStateJson( r );
			}
			else
			{
				const side_t &d = sides[i];
				zx::mcp::SideStateRow r;
				r.index = i;
				r.top = textureName( d.GetTexture( side_t::top ));
				r.mid = textureName( d.GetTexture( side_t::mid ));
				r.bottom = textureName( d.GetTexture( side_t::bottom ));
				r.light = d.Light;
				r.flags = d.Flags;
				r.offsets = offsets;
				for ( int part = 0; part < 3; part++ )
				{
					r.partOffsets[part * 2] = FIXED2DBL( d.GetTextureXOffset( part ));
					r.partOffsets[part * 2 + 1] = FIXED2DBL( d.GetTextureYOffset( part ));
					r.partScales[part * 2] = FIXED2DBL( d.GetTextureXScale( part ));
					r.partScales[part * 2 + 1] = FIXED2DBL( d.GetTextureYScale( part ));
				}
				body += zx::mcp::ComputeSideStateJson( r );
			}
		}
		body += "]}";
		SendOk( id, body );
	}
	else if ( cmd == "net.state" )
	{
		// [rc4l] This instance's side of a netgame: its role and tic, a client's connection, the server tic it last heard of and its ping, and a server's clients.
		const int state = NETWORK_GetState();
		std::string body = "{\"role\":\"" + std::string( zx::mcp::ComputeNetRoleName( state )) + "\",\"gametic\":" + I( gametic );
		if ( state == NETSTATE_CLIENT )
		{
			body += ",\"connection\":\"" + std::string( zx::mcp::ComputeConnectionStateName( CLIENT_GetConnectionState() )) + "\"";
			body += ",\"serverTic\":" + I( CLIENT_GetLatestServerGametic() );
			body += ",\"lastPacketTic\":" + I( (long long)CLIENT_GetLastServerTick() );
			body += ",\"consoleplayer\":" + I( consoleplayer );
			body += ",\"ping\":" + I( (long long)players[consoleplayer].ulPing );
			body += ",\"fullUpdateIncomplete\":" + B( CLIENT_GetFullUpdateIncomplete() );
			// [rc4l] The account this client's server says it plays as.
			body += ",\"account\":\"" + zx::json::ComputeJsonEscape( CLIENT_GetPlayerAccountName( consoleplayer ).GetChars() ) + "\"";
			// [Doruk-Aksoy] Whether this client still holds itself a spectator, which it does for a round trip after the server already holds it playing.
			body += ",\"spectating\":" + B( players[consoleplayer].bSpectating );
		}
		if ( state == NETSTATE_SERVER )
		{
			body += ",\"clients\":[";
			bool first = true;
			for ( ULONG i = 0; i < MAXPLAYERS; i++ )
			{
				if ( !SERVER_IsValidClient( i )) continue;
				const CLIENT_s *cl = SERVER_GetClient( i );
				zx::mcp::NetClientRow r;
				r.player = (int)i;
				r.name = players[i].userinfo.GetName();
				r.state = (int)cl->State;
				r.ping = (int)players[i].ulPing;
				r.lastServerTic = cl->lLastServerGametic;
				r.clientTic = cl->ulClientGameTic;
				r.spectating = players[i].bSpectating;
				r.bot = players[i].bIsBot;
				r.account = cl->GetAccountName().GetChars();
				body += ( first ? "" : "," ) + zx::mcp::ComputeNetClientJson( r );
				first = false;
			}
			body += "]";
		}
		body += "}";
		SendOk( id, body );
	}
	else if ( cmd == "input.event" )
	{
		long ev = 0, sub = 0, d1 = 0, d2 = 0, d3 = 0, x = 0, y = 0;
		GetInt( args, "evtype", ev );
		GetInt( args, "subtype", sub );
		GetInt( args, "data1", d1 );
		GetInt( args, "data2", d2 );
		// [Doruk-Aksoy] A GUI event's GKM_ modifier bits, so tests can send a Ctrl or Alt click.
		GetInt( args, "data3", d3 );
		// [Doruk-Aksoy] A mouse move's counts, as the mouse itself posts them.
		GetInt( args, "x", x );
		GetInt( args, "y", y );
		MCP_PostInputEvent( (int)ev, (int)sub, (int)d1, (int)d2, (int)d3, (int)x, (int)y );
		SendOk( id, "{\"posted\":true}" );
	}
	else if ( cmd == "input.axis" )
	{
		// Synthetic analog stick: hold named axes at float values in [-1,1]. Any subset may be given;
		// unspecified axes keep their held value. {"clear":true} releases the override entirely.
		// [MGOOOOOO] GetBool, which reads the {"clear":true} every caller sends; GetInt read digits alone, so the stick was never let go.
		bool clear = false;
		GetBool( args, "clear", clear );
		if ( clear )
		{
			g_axisActive = false;
			for ( int i = 0; i < NUM_JOYAXIS; ++i ) g_axisOverride[i] = 0.0f;
			SendOk( id, "{\"active\":false}" );
		}
		else
		{
			struct { const char *key; int idx; } map[] = {
				{ "yaw", JOYAXIS_Yaw }, { "pitch", JOYAXIS_Pitch },
				{ "forward", JOYAXIS_Forward }, { "side", JOYAXIS_Side }, { "up", JOYAXIS_Up },
			};
			double v = 0.0;
			for ( unsigned k = 0; k < sizeof( map ) / sizeof( map[0] ); ++k )
			{
				if ( GetFloat( args, map[k].key, v ) )
				{
					if ( v > 1.0 ) v = 1.0; else if ( v < -1.0 ) v = -1.0;
					g_axisOverride[map[k].idx] = (float)v;
				}
			}
			g_axisActive = true;
			std::string body = "{\"active\":true,\"yaw\":" + std::to_string( g_axisOverride[JOYAXIS_Yaw] )
				+ ",\"pitch\":" + std::to_string( g_axisOverride[JOYAXIS_Pitch] )
				+ ",\"forward\":" + std::to_string( g_axisOverride[JOYAXIS_Forward] )
				+ ",\"side\":" + std::to_string( g_axisOverride[JOYAXIS_Side] )
				+ ",\"up\":" + std::to_string( g_axisOverride[JOYAXIS_Up] ) + "}";
			SendOk( id, body );
		}
	}
	else if ( cmd == "input.look" )
	{
		// Precise relative view rotation, in DEGREES. yaw>0 = left, pitch>0 = down (intuitive), which
		// map to the engine's own turn functions (Button_Left is -yaw, Button_LookDown is -pitch).
		// These drive LocalViewAngle through the ticcmd, so it works single-player AND as a netclient;
		// the view updates on the next tic (advance one tic, or let a running game apply it).
		double yaw = 0.0, pitch = 0.0;
		bool haveYaw = GetFloat( args, "yaw", yaw );
		bool havePitch = GetFloat( args, "pitch", pitch );
		if ( haveYaw && yaw != 0.0 ) G_AddViewAngle( (int)( -DegreesToViewUnits( yaw ) ) );
		if ( havePitch && pitch != 0.0 ) G_AddViewPitch( (int)( -DegreesToViewUnits( pitch ) ) );
		// Report the pawn's CURRENT facing (pre-tic) in degrees so a caller can diff across a step.
		AActor *mo = ( consoleplayer >= 0 && consoleplayer < MAXPLAYERS ) ? players[consoleplayer].mo : NULL;
		double angleDeg = mo ? ( (double)(unsigned long)mo->angle * 360.0 / 4294967296.0 ) : 0.0;
		std::string body = "{\"requested\":{\"yaw\":" + std::to_string( yaw ) + ",\"pitch\":" + std::to_string( pitch )
			+ "},\"angle_deg\":" + std::to_string( angleDeg ) + "}";
		SendOk( id, body );
	}
	else if ( cmd == "input.windowpoint" )
	{
		// [rc4l] Where a window pixel lands in render pixels as Windows' mouse handler maps it, so a scenario checks menu hover at a render scale without OS input.
		long x = 0, y = 0;
		GetInt( args, "x", x );
		GetInt( args, "y", y );
		int mx = (int)x, my = (int)y;
		if ( screen != NULL ) screen->ScaleCoordsFromWindow( mx, my );
		SendOk( id, "{\"x\":" + I( mx ) + ",\"y\":" + I( my ) + ",\"width\":" + I( screen != NULL ? screen->GetWidth() : 0 )
			+ ",\"height\":" + I( screen != NULL ? screen->GetHeight() : 0 ) + "}" );
	}
	else if ( cmd == "perf.capture" )
	{
		long frames = 120, warmup = 3;
		GetInt( args, "frames", frames );
		GetInt( args, "warmup", warmup );
		if ( frames < 1 ) frames = 1;
		g_perfWant = (int)frames;
		g_perfWarmup = warmup > 0 ? (int)warmup : 0;
		g_perfTotal.clear(); g_perfSim.clear(); g_perfRender.clear();
		g_perfCapturing = true;
		// The summary arrives asynchronously as a "perf" event once `frames` frames are collected.
		SendOk( id, std::string( "{\"capturing\":true,\"frames\":" ) + I( frames ) + ",\"warmup\":" + I( warmup ) + "}" );
	}
	else if ( cmd == "perf.ticprof" )
	{
		// Arm the per-tic sim profiler: times the next `tics` game tics with a phase split
		// (G_Ticker total incl. net-command execution, P_Ticker, thinkers, effects, specials).
		// The per-tic array arrives asynchronously as a "ticprof" event. Combine with sim.pause +
		// sim.step to dissect a specific tic (e.g. the one that runs "kill monsters").
		long tics = 35;
		GetInt( args, "tics", tics );
		// [rc4l] The phases are features/telemetry's sim zones, which time nothing while fua_telemetry is off.
		if ( !zx::telemetry::g_enabled )
		{
			SendErr( id, "perf.ticprof reads features/telemetry's sim zones, and fua_telemetry is off" );
			return;
		}
		MCP_TicProf_Arm( (int)tics );
		SendOk( id, std::string( "{\"capturing\":true,\"tics\":" ) + I( tics ) + "}" );
	}
	else if ( cmd == "perf.acsprofile" )
	{
		// [MGOOOOOO] acsprofile's counts as JSON: reset clears them first, callers turns on or off the split of each script's runs by the class of the actor each started with.
		bool reset = false, callers = false;
		long limit = 0;
		GetBool( args, "reset", reset );
		const bool setCallers = GetBool( args, "callers", callers );
		GetInt( args, "limit", limit );
		SendOk( id, MCP_AcsProfile_Report( reset, setCallers ? ( callers ? 1 : 0 ) : -1, limit > 0 ? (size_t)limit : 0 ) );
	}
	else if ( cmd == "perf.sample" )
	{
		// Flat self-time profile of the main thread: which functions the CPU was actually inside.
		// Runs on its own thread, so this returns at once and the table arrives as a "sample" event.
		// Bracket it with sim.pause/sim.step to attribute the samples to a known tic range, which is
		// the thing an external sampler cannot do.
		if ( MCP_Sample_Running( ) )
		{
			SendErr( id, "a sample run is already in progress" );
			return;
		}

		long seconds = 2, hz = 1000, top = 20, engineOnly = 0, ticMin = 0, ticMax = 0, stacks = 0;
		GetInt( args, "seconds", seconds );
		GetInt( args, "hz", hz );
		GetInt( args, "top", top );
		GetInt( args, "engine", engineOnly );
		// Keep only the samples that landed in a leveltime range (0,0 = all of them). Ask
		// perf.ticprof which tics were expensive, then ask here for exactly those.
		GetInt( args, "tic_min", ticMin );
		GetInt( args, "tic_max", ticMax );
		// [rc4l] stacks 1 walks each sample's stack too, for an inclusive table of where the time went from.
		GetInt( args, "stacks", stacks );
		// [rc4l] game 1 samples the thread running tics beside the main one (fua_gamethread), which the main thread's samples never show.
		long game = 0;
		GetInt( args, "game", game );
		// [Doruk-Aksoy] all 1 samples every thread the process has, together, for work on threads the engine does not name (Diligent's shader compile pool).
		long all = 0;
		GetInt( args, "all", all );

		if ( !MCP_Sample_Arm( (double)seconds, (int)hz, engineOnly != 0, (int)top,
			(int)ticMin, (int)ticMax, stacks != 0, game != 0, all != 0 ) )
		{
			SendErr( id, game != 0 ? "the game thread has not run a tic yet (fua_gamethread off, or no level)"
				: "no in-engine sampler on this platform (macOS and Linux use fuactl's external sample/perf backend)" );
			return;
		}

		SendOk( id, std::string( "{\"sampling\":true,\"seconds\":" ) + I( seconds ) +
			",\"hz\":" + I( hz ) + ",\"tic_min\":" + I( ticMin ) + ",\"tic_max\":" + I( ticMax ) + "}" );
	}
	else if ( cmd == "perf.counters" )
	{
		int actors = 0;
		if ( InLevel() )
		{
			TThinkerIterator<AActor> it;
			while ( it.Next() != NULL ) ++actors;
			// [Kaori-Chani] And a snapshot client's mirrors standing in for actors.
			unsigned int snapId = 0;
			for ( unsigned int k = 0; k < zx::netsnapshot::MirrorCount(); ++k )
				actors += ( zx::netsnapshot::StandingMirrorAt( k, snapId ) != NULL ) ? 1 : 0;
		}
		std::string body = "{\"actors\":" + I( actors );
		body += ",\"numsegs\":" + I( numsegs );
		body += ",\"leveltime\":" + I( level.time );
		// [rc4l] Every features/telemetry counter as fua_stats json gives it, so a driver reads the same numbers a player's console does.
		body += ",\"telemetry\":" + zx::telemetry::StatsJson( "" ) + "}";
		SendOk( id, body );
	}
	else if ( cmd == "world.particles" )
	{
		// [Doruk-Aksoy] Every live particle, newest first, so a scenario can check what a script spawned (particles are no actors).
		std::string body = "{\"tic\":" + I( gametic ) + ",\"particles\":[";
		bool first = true;
		for ( WORD i = InLevel() ? ActiveParticles : NO_PARTICLE; i != NO_PARTICLE; i = Particles[i].tnext )
		{
			const particle_t &p = Particles[i];
			zx::mcp::ParticleRow row;
			row.x = FIXED2DBL( p.x ); row.y = FIXED2DBL( p.y ); row.z = FIXED2DBL( p.z );
			row.alpha = p.alpha; row.fadestep = p.fadestep; row.size = p.size; row.sizestep = p.sizestep;
			row.ttl = p.ttl;
			row.color = (unsigned)p.color & 0xFFFFFF;
			row.bright = p.bright != 0;
			body += ( first ? "" : "," ) + zx::mcp::ComputeParticleRowJson( row );
			first = false;
		}
		SendOk( id, body + "]}" );
	}
	else if ( cmd == "world.quakes" )
	{
		// [Doruk-Aksoy] Every running earthquake (features/quake), and the roll the last view took from its quakes, so a scenario can hold a client's to the server's.
		std::string body = "{\"tic\":" + I( gametic ) + ",\"viewroll\":" + std::to_string( viewquakeroll ) + ",\"quakes\":[";
		bool first = true;
		TThinkerIterator<DEarthquake> quakes( STAT_EARTHQUAKE );
		for ( DEarthquake *q = InLevel() ? quakes.Next() : NULL; q != NULL; q = quakes.Next() )
		{
			zx::mcp::QuakeRow row;
			row.netId = zx::netsnapshot::NetIDOf( q->m_Spot ); // [Kaori-Chani] a mirror's own id
			row.countdown = q->m_Countdown; row.countdownStart = q->m_CountdownStart; row.flags = q->m_Flags;
			row.highpoint = q->m_Highpoint; row.miniCount = q->m_MiniCount; row.damage = q->m_Damage;
			for ( int k = 0; k < 3; k++ ) { row.intensity[k] = q->m_Intensity[k]; row.waveSpeed[k] = q->m_WaveSpeed[k]; }
			row.falloff = q->m_Falloff; row.rollIntensity = q->m_RollIntensity; row.rollWave = q->m_RollWave;
			row.damageRadius = q->m_DamageRadius; row.tremorRadius = q->m_TremorRadius;
			row.damageMultiplier = q->m_DamageMultiplier; row.thrustMultiplier = q->m_ThrustMultiplier;
			body += ( first ? "" : "," ) + zx::mcp::ComputeQuakeRowJson( row );
			first = false;
		}
		SendOk( id, body + "]}" );
	}
	else if ( cmd == "world.cameratextures" )
	{
		// [Kaori-Chani] Every camera texture (SetCameraToTexture), its camera by the net id scripts
		// see, so a scenario can hold a client's to the server's.
		std::string body = "{\"tic\":" + I( gametic ) + ",\"textures\":[";
		bool first = true;
		FCanvasTextureInfo *info = InLevel() ? FCanvasTextureInfo::GetList() : NULL;
		for ( ; info != NULL; info = info->Next )
		{
			zx::mcp::CameraTexRow row;
			const FTexture *tex = TexMan[info->PicNum];
			row.texture = ( tex != NULL ) ? tex->Name.GetChars() : "";
			row.fov = info->FOV;
			const AActor *camera = info->Viewpoint;
			row.netId = ( camera != NULL ) ? zx::netsnapshot::NetIDOf( camera ) : 0;
			row.mirror = ( camera != NULL ) && (( camera->NetworkFlags & NETFL_MIRROR ) != 0 );
			body += ( first ? "" : "," ) + zx::mcp::ComputeCameraTexRowJson( row );
			first = false;
		}
		SendOk( id, body + "]}" );
	}
	else if ( cmd == "world.thinkers" )
	{
		// [Kaori-Chani] How many thinkers of each class are live, args.class keeping that class and
		// its subclasses, so a scenario can hold a client's count to the server's.
		std::string name;
		const PClass *type = RUNTIME_CLASS( DThinker );
		if ( GetStr( args, "class", name ) && !name.empty() )
		{
			type = PClass::FindClass( FName( name.c_str( ), true ));
			if (( type == NULL ) || ( type->IsDescendantOf( RUNTIME_CLASS( DThinker )) == false ))
			{
				SendErr( id, "world.thinkers: no such thinker class" );
				return;
			}
		}
		std::map<std::string, int> counts;
		if ( InLevel() )
		{
			FThinkerIterator it( type );
			DThinker *thinker;
			while (( thinker = it.Next( )) != NULL )
				++counts[thinker->GetClass( )->TypeName.GetChars( )];
		}
		std::string body = "{\"tic\":" + I( gametic ) + ",\"thinkers\":[";
		bool first = true;
		for ( const auto &count : counts )
		{
			zx::mcp::ThinkerCountRow row;
			row.cls = count.first;
			row.count = count.second;
			body += ( first ? "" : "," ) + zx::mcp::ComputeThinkerCountJson( row );
			first = false;
		}
		SendOk( id, body + "]}" );
	}
	else if ( cmd == "world.skybox" )
	{
		// [Kaori-Chani] The level's default skybox, and with args.sector that sector's skyboxes and
		// bits, so a scenario can hold a client's to the server's.
		const ASkyViewpoint *box = InLevel() ? P_GetDefaultSkybox() : NULL;
		std::string body = "{\"tic\":" + I( gametic ) + ",\"default\":"
			+ ComputeSkyboxJson( SkyboxRowOf( box ));
		long sectorIndex = -1;
		if ( GetInt( args, "sector", sectorIndex ))
		{
			if ( !InLevel() || ( sectorIndex < 0 ) || ( sectorIndex >= numsectors ))
			{
				SendErr( id, "world.skybox: args.sector is not a sector of this level" );
				return;
			}
			sector_t &sec = sectors[sectorIndex];
			SectorSkyboxRow row;
			row.index = (int)sectorIndex;
			// [Doruk-Aksoy] features/portals: each plane's slot as the pointer and bit it replaced.
			const SkyboxPlane ceiling = P_SkyboxPlaneOf( &sec, sector_t::ceiling );
			const SkyboxPlane floor = P_SkyboxPlaneOf( &sec, sector_t::floor );
			row.ceiling = SkyboxRowOf( ceiling.own );
			row.floor = SkyboxRowOf( floor.own );
			row.noCeiling = ceiling.plain;
			row.noFloor = floor.plain;
			body += ",\"sector\":" + ComputeSectorSkyboxJson( row );
		}
		SendOk( id, body + "}" );
	}
	else if ( cmd == "world.portals" )
	{
		// [Doruk-Aksoy] features/portals' two tables and the links between its groups, and with args.sector a sector's slots and plane flags, with args.line a line's portal and copied slot.
		if ( !InLevel() )
		{
			SendErr( id, "world.portals: no level" );
			return;
		}
		std::string body = "{\"tic\":" + I( gametic ) + ",\"sector\":[";
		for ( unsigned i = 0; i < sectorPortals.Size(); i++ )
		{
			FSectorPortal &p = sectorPortals[i];
			zx::portaltable::SectorPortalRow row;
			row.index = (int)i;
			row.type = p.mType;
			row.flags = p.mFlags;
			row.plane = p.mPlane;
			row.origin = p.mOrigin != NULL ? (int)( p.mOrigin - sectors ) : -1;
			row.destination = p.mDestination != NULL ? (int)( p.mDestination - sectors ) : -1;
			row.dx = FIXED2DBL( p.mXDisplacement );
			row.dy = FIXED2DBL( p.mYDisplacement );
			row.planeZ = FIXED2DBL( p.mPlaneZ );
			row.skybox = ComputeSkyboxJson( SkyboxRowOf( p.mSkybox ));
			body += ( i ? "," : "" ) + zx::portaltable::ComputeSectorPortalJson( row );
		}
		body += "],\"line\":[";
		for ( unsigned i = 0; i < linePortals.Size(); i++ )
		{
			const FLinePortal &p = linePortals[i];
			zx::portaltable::LinePortalRow row;
			row.index = (int)i;
			row.origin = p.mOrigin != NULL ? (int)( p.mOrigin - lines ) : -1;
			row.destination = p.mDestination != NULL ? (int)( p.mDestination - lines ) : -1;
			row.type = p.mType;
			row.flags = p.mFlags;
			row.defFlags = p.mDefFlags;
			row.align = p.mAlign;
			row.dx = FIXED2DBL( p.mXDisplacement );
			row.dy = FIXED2DBL( p.mYDisplacement );
			row.angle = ANGLE2DBL( p.mAngleDiff );
			body += ( i ? "," : "" ) + zx::portaltable::ComputeLinePortalJson( row );
		}
		body += "],\"links\":" + P_PortalGroupsJson();
		long index = -1;
		if ( GetInt( args, "sector", index ))
		{
			if (( index < 0 ) || ( index >= numsectors ))
			{
				SendErr( id, "world.portals: args.sector is not a sector of this level" );
				return;
			}
			const int flags[2] = { sectors[index].GetFlags( sector_t::floor ), sectors[index].GetFlags( sector_t::ceiling ) };
			body += ",\"group\":" + I( sectors[index].PortalGroup );
			body += ",\"planes\":" + zx::portaltable::ComputeSectorPlanesJson( (int)index, sectors[index].Portals, flags );
		}
		if ( GetInt( args, "line", index ))
		{
			if (( index < 0 ) || ( index >= numlines ))
			{
				SendErr( id, "world.portals: args.line is not a line of this level" );
				return;
			}
			body += ",\"lineportal\":" + zx::portaltable::ComputeLinePortalsJson( (int)index, lines[index].portalindex, lines[index].portaltransferred );
		}
		SendOk( id, body + "}" );
	}
	else if ( cmd == "world.translation" )
	{
		// [Doruk-Aksoy] One translation table by its actor value (args.translation) or TRNSLATE name (args.name): its remap and colours, with the
		// game palette's colours and order, so a judge can check every entry a range wrote against the formula.
		long value = 0;
		std::string name;
		if ( GetStr( args, "name", name ) && !name.empty() ) value = R_FindCustomTranslation( FName( name.c_str() ));
		else GetInt( args, "translation", value );
		FRemapTable *table = value > 0 ? TranslationToTable( (int)value ) : NULL;
		if ( table == NULL || table->NumEntries < 256 ) { SendErr( id, "world.translation: no such translation" ); return; }
		int64_t remap[256], colors[256], base[256], order[256];
		const auto rgb = []( PalEntry p ) { return (int64_t)( ( p.r << 16 ) | ( p.g << 8 ) | p.b ); };
		for ( int i = 0; i < 256; i++ )
		{
			remap[i] = table->Remap[i];
			colors[i] = rgb( table->Palette[i] );
			base[i] = rgb( GPalette.BaseColors[i] );
			order[i] = GPalette.Remap[i];
		}
		SendOk( id, "{\"translation\":" + I( (int)value ) + "," + zx::mcp::ComputeIntListJson( "remap", remap, 256 ) + "," + zx::mcp::ComputeIntListJson( "palette", colors, 256 )
			+ "," + zx::mcp::ComputeIntListJson( "base", base, 256 ) + "," + zx::mcp::ComputeIntListJson( "order", order, 256 ) + "}" );
	}
	else if ( cmd == "world.sectors" )
	{
		// Query the level's sectors -- by default only those with a special or damage set;
		// {damaging:1} narrows to floors that actually hurt. Each row carries a point GUARANTEED
		// inside the sector (centroid of its first GL subsector, which is convex) so a driver can
		// navigate there; the bbox-center soundorg lies OUTSIDE ring-shaped sectors.
		if ( !InLevel() )
		{
			SendErr( id, "not in a level" );
			return;
		}
		long damaging = 0, limit = 64;
		GetInt( args, "damaging", damaging );
		GetInt( args, "limit", limit );

		TArray<int> firstss;
		firstss.Resize( numsectors );
		for ( int i = 0; i < numsectors; ++i ) firstss[i] = -1;
		for ( int i = 0; i < numsubsectors; ++i )
		{
			int s = (int)( subsectors[i].sector - sectors );
			if ( s >= 0 && s < numsectors && firstss[s] < 0 ) firstss[s] = i;
		}

		std::string arr = "[";
		int n = 0;
		for ( int i = 0; i < numsectors && n < limit; ++i )
		{
			int dmg = DamageTint_SectorDamage( &sectors[i] );
			if ( damaging ? dmg <= 0 : ( sectors[i].special == 0 && sectors[i].damage.amount == 0 ))
				continue;

			double cx = 0, cy = 0;
			if ( firstss[i] >= 0 )
			{
				subsector_t &ss = subsectors[firstss[i]];
				for ( DWORD k = 0; k < ss.numlines; ++k )
				{
					cx += FIXED2FLOAT( ss.firstline[k].v1->x );
					cy += FIXED2FLOAT( ss.firstline[k].v1->y );
				}
				cx /= ss.numlines;
				cy /= ss.numlines;
			}

			FTexture *ft = TexMan[sectors[i].GetTexture( sector_t::floor )];
			const std::string tn = zx::json::ComputeJsonEscape( ft ? ft->Name.GetChars() : "" );

			if ( n ) arr += ",";
			arr += "{\"i\":" + I( i ) + ",\"special\":" + I( sectors[i].special )
				+ ",\"damage\":" + I( sectors[i].damage.amount ) + ",\"dmg\":" + I( dmg )
				+ ",\"tex\":\"" + tn + "\",\"x\":" + I( (long long)cx ) + ",\"y\":" + I( (long long)cy ) + "}";
			++n;
		}
		arr += "]";
		SendOk( id, "{\"count\":" + I( n ) + ",\"sectors\":" + arr + "}" );
	}
	else if ( cmd == "player.layers" )
	{
		// [Doruk-Aksoy] A player's weapon layers in draw order (args.player, else the console player's), each one's state named by owner and offset as the server sends it, so a client's can be held to the server's.
		long who = consoleplayer;
		GetInt( args, "player", who );
		if ( !InLevel() || who < 0 || who >= MAXPLAYERS || !playeringame[who] )
		{
			SendErr( id, "player.layers: no such player in a level" );
			return;
		}
		const player_t &player = players[who];
		std::string body = "{\"layers\":[";
		for ( unsigned i = 0; i < player.psprites.Size(); i++ )
		{
			const pspdef_t &psp = player.psprites.Element( i );
			zx::mcp::PSpriteLayerRow row;
			row.layer = psp.layer;
			const PClass *owner = psp.state != NULL ? FState::StaticFindStateOwner( psp.state ) : NULL;
			if ( owner != NULL && owner->ActorInfo != NULL )
			{
				row.owner = owner->TypeName.GetChars();
				row.offset = (int)( psp.state - owner->ActorInfo->OwnedStates );
			}
			if ( psp.sprite >= 0 && (unsigned)psp.sprite < sprites.Size() )
				row.sprite = std::string( sprites[psp.sprite].name, strnlen( sprites[psp.sprite].name, 4 ));
			row.frame = psp.frame;
			row.tics = psp.tics;
			row.sx = FIXED2FLOAT( psp.sx ); row.sy = FIXED2FLOAT( psp.sy );
			row.scaleX = FIXED2FLOAT( psp.scalex ); row.scaleY = FIXED2FLOAT( psp.scaley );
			row.rotation = psp.rotation; row.pivotX = psp.pivotx; row.pivotY = psp.pivoty;
			row.alpha = FIXED2FLOAT( psp.alpha );
			row.flags = (int)psp.Flags;
			row.translation = psp.Translation;
			row.pawnOwned = psp.pawnOwned;
			body += ( i ? "," : "" ) + zx::mcp::ComputePSpriteLayerJson( row );
		}
		SendOk( id, body + "]}" );
	}
	else if ( cmd == "player.shown" )
	{
		// [Kaori-Chani] The frames that drew a player (args.player, else the console player) since
		// this was last asked of them, which starts them being kept: where each showed them, and
		// their newest snapshot's place and the tics waiting as its tic was played.
		long who = consoleplayer;
		GetInt( args, "player", who );
		if ( !InLevel() || who < 0 || who >= MAXPLAYERS || !playeringame[who] )
		{
			SendErr( id, "player.shown: no such player in a level" );
			return;
		}
		std::vector<zx::netsnapshot::SnapShownFrame> frames;
		const unsigned int lost = zx::netsnapshot::TakeShownFrames( (int)who, frames );
		std::string body = "{\"lost\":" + I( lost ) + ",\"frames\":[";
		for ( size_t i = 0; i < frames.size(); i++ )
		{
			const zx::netsnapshot::SnapShownFrame &f = frames[i];
			const double at[3] = { FIXED2DBL( f.at[0] ), FIXED2DBL( f.at[1] ),
				FIXED2DBL( f.at[2] ) };
			const double newest[3] = { FIXED2DBL( f.newest[0] ), FIXED2DBL( f.newest[1] ),
				FIXED2DBL( f.newest[2] ) };
			body += ( i ? "," : "" ) + zx::mcp::ComputeShownFrameJson(
				f.tic + FIXED2DBL( f.frac ), at, f.waits, newest );
		}
		SendOk( id, body + "]}" );
	}
	else if ( cmd == "player.camera" )
	{
		// [rc4l] Where the player is and what they are looking at, in the units setpos takes.
		//
		// A bug report is a camera. Every other route to one loses the precision that decides whether
		// a repro lands on the step someone is describing or the step above it: coordinates read off a
		// screenshot are integers, and fua_look's direction vector is rounded to two decimals, which
		// at three hundred units is fifteen units of miss. Reproducing the same reported fault in
		// three slightly wrong places is what this is for.
		//
		// Read-only, so it is safe against an instance somebody is playing -- which is the point. The
		// person who found the fault should not have to stop and read numbers off their own screen.
		if ( !InLevel() )
		{
			SendErr( id, "not in a level" );
			return;
		}
		AActor *mo = ( consoleplayer >= 0 && consoleplayer < MAXPLAYERS ) ? players[consoleplayer].mo : NULL;
		if ( mo == NULL )
		{
			SendErr( id, "no player pawn" );
			return;
		}
		const double yaw = (double)mo->angle * 360.0 / 4294967296.0;
		// Positive is DOWNWARD, matching both the actor's own convention and setpos's.
		const double pitch = (double)(signed int)mo->pitch * 360.0 / 4294967296.0;
		const sector_t *sec = mo->Sector;
		// [Doruk-Aksoy] The weapon layer's offset, the view's blend and the mugshot's last state, which A_WeaponOffset, A_SetBlend and A_SetMugshotState set.
		const pspdef_t *weapon = players[consoleplayer].psprites.Find( ps_weapon );
		FString mugshot = zx::decorateuzdoom::LastLocalMugShotState();
		mugshot.ReplaceChars( '"', '\'' );
		// [Doruk-Aksoy] The strongest blend the player's inventory gives the view this tic, which a running-out powerup blinks.
		int invBlend = 0;
		for ( AInventory *item = mo->Inventory; item != NULL; item = item->Inventory )
			invBlend = MAX( invBlend, (int)item->GetBlend( ).a );
		FString out;
		out.Format( "{\"x\":%.3f,\"y\":%.3f,\"z\":%.3f,\"yaw\":%.4f,\"pitch\":%.4f,"
					"\"viewz\":%.3f,\"floorz\":%.3f,\"ceilingz\":%.3f,\"sector\":%d,"
					"\"fov\":%.3f,\"desiredFov\":%.3f,\"map\":\"%s\","
					"\"wsx\":%.3f,\"wsy\":%.3f,\"blendA\":%.4f,\"mugshot\":\"%s\",\"invBlendA\":%d,\"viewFov\":%.3f,\"eyez\":%.3f}",
					FIXED2FLOAT( mo->x ), FIXED2FLOAT( mo->y ), FIXED2FLOAT( mo->z ),
					yaw, pitch,
					FIXED2FLOAT( viewz ), FIXED2FLOAT( mo->floorz ), FIXED2FLOAT( mo->ceilingz ),
					sec != NULL ? (int)( sec - sectors ) : -1,
					// [rc4l] The FOV the view has reached and the one it steps toward, which the server's limits bound.
					players[consoleplayer].FOV, players[consoleplayer].DesiredFOV,
					level.MapName.GetChars(),
					weapon != NULL ? FIXED2FLOAT( weapon->sx ) : 0.0, weapon != NULL ? FIXED2FLOAT( weapon->sy ) : 0.0,
					players[consoleplayer].BlendA, mugshot.GetChars(), invBlend,
					// [Doruk-Aksoy] The FOV the view draws with this frame, a camera actor's CameraFOV when the player looks through one.
					FOV_InterpolatedForFrame( consoleplayer ),
					// [MGOOOOOO] The player's own eye as the last tic left it, where viewz is the last drawn frame's and can be a tic behind.
					FIXED2FLOAT( players[consoleplayer].viewz ) );
		SendOk( id, out.GetChars() );
	}
	else if ( cmd == "player.setpos" )
	{
		// Teleport the console player to (x, y) map units, snapped to the floor. Dev tool for
		// driving verification -- single-player instances only (a netgame would desync).
		if ( !InLevel() )
		{
			SendErr( id, "not in a level" );
			return;
		}
		if ( IsNetInstance() )
		{
			SendErr( id, "single-player instances only" );
			return;
		}
		// [rc4l] FRACTIONAL map units, for the same reason the angle is fractional. Whole units put a
		// camera up to half a unit off the one being reproduced, which at any distance is enough to
		// frame a different texel of the thing under examination -- and player.camera reports three
		// decimals, so a position recorded from a live session could not be replayed exactly.
		double x = 0, y = 0;
		if ( !GetFloat( args, "x", x ) || !GetFloat( args, "y", y ))
		{
			SendErr( id, "need x and y (map units)" );
			return;
		}
		AActor *mo = ( consoleplayer >= 0 && consoleplayer < MAXPLAYERS ) ? players[consoleplayer].mo : NULL;
		if ( mo == NULL )
		{
			SendErr( id, "no player pawn" );
			return;
		}
		// [rc4l] Refuse a destination the player could not stand in, rather than forcing it.
		//
		// This forced the move unconditionally, which is a noclip with extra steps: a warp to a spot
		// inside a wall succeeded, reported success, and left the camera embedded in geometry looking
		// at the inside of a column. A whole grid probe went through solid rock that way and reported
		// every cell as reachable. Worse, the shots taken from those cameras look like renderer faults
		// -- surfaces missing, geometry inside out -- when they are only a camera somewhere no camera
		// can be, so they cost a diagnosis each.
		//
		// Callers that genuinely need the old behaviour ask for it; everyone else gets told the spot
		// is solid and keeps their previous position, which is recoverable.
		long force = 0;
		GetInt( args, "force", force );
		const fixed_t fx = FLOAT2FIXED( x ), fy = FLOAT2FIXED( y );
		// P_TeleportMove is not the check: teleports deliberately ignore blocking lines, so it
		// happily lands the player inside a wall and returns true. P_CheckPosition is the one that
		// answers whether a body of this radius fits there.
		// [rc4l] Read the height FIRST, because everything below depends on which one is used.
		//
		// With a 3D floor there is no single "the floor" at an (x, y): floorz is the slab's top if the
		// actor is above it and the real floor if it is below. Both the fit check and the teleport
		// resolve that from the actor's CURRENT z, so asking to stand under a 3D floor while the pawn
		// is above one was answered with the slab -- the requested height was then discarded for being
		// below "the floor", and the camera arrived on the roof of the very thing it was sent beneath.
		// A spot recorded from a live session under a walkway could not be replayed at all.
		double atZ = 0;
		const bool haveZ = GetFloat( args, "z", atZ );
		const fixed_t oldZ = mo->z;
		if ( haveZ ) mo->z = FLOAT2FIXED( atZ );

		if ( force == 0 && !P_CheckPosition( mo, fx, fy ))
		{
			mo->z = oldZ;   // refused, so leave the pawn exactly as it was
			SendErr( id, "that spot is solid or occupied -- pass force:1 to go there anyway" );
			return;
		}
		P_TeleportMove( mo, fx, fy, mo->z, true );   // mo->z is the requested height by now
		// [rc4l] Stand on the floor, unless the caller asked for a specific height.
		//
		// Snapping is right for reproducing where somebody was standing, and wrong for looking at
		// something from ABOVE -- which is the view that settles whether a mark creeping from a wall
		// onto the floor actually lands under itself. There was no way to get a camera up there, so
		// that check was being made from eye level at a shallow angle, where a smear and a correct
		// continuation look the same.
		// Now that the move has resolved the floor AT that height, a requested z above it stands, and
		// one below it means "put me on the ground here" rather than "ignore what I asked for".
		if ( haveZ && atZ > FIXED2DBL( mo->floorz ) )
			mo->z = FLOAT2FIXED( atZ );
		else
			mo->z = mo->floorz;

		// [rc4l] Optional facing, in degrees, 0 = east and 90 = north like every other angle a Doom
		// tool prints. This used to be silently dropped: callers passed "angle" alongside x and y,
		// got a success reply, and arrived pointing wherever they had been looking before. Every
		// warp-and-compare that way faced a wall instead of the thing it was sent to look at, and the
		// screenshots looked like a rendering bug rather than a tool that ignored an argument.
		// [rc4l] FRACTIONAL degrees. These were whole numbers, which is coarser than it sounds: at
		// three hundred units a degree of yaw is five units of miss, and a reported fault that lives
		// on one step riser reproduces on the next one along. player.camera reports four decimals so
		// a camera can be recorded and replayed onto the same texel; taking integers here would throw
		// that away at the last step. Accepts "angle" or "yaw" for the same thing, since half the
		// callers already wrote one and half the other.
		double angleDeg = 0;
		if ( GetFloat( args, "angle", angleDeg ) || GetFloat( args, "yaw", angleDeg ))
		{
			mo->angle = zx::ComputeFloatToAngle( angleDeg * 4294967296.0 / 360.0 );
			if ( mo->player != NULL )
			{
				mo->player->mo->angle = mo->angle;
				mo->player->cmd.ucmd.yaw = 0;
			}
		}
		double pitchDeg = 0;
		if ( GetFloat( args, "pitch", pitchDeg ) && mo->player != NULL )
			mo->pitch = (int)( pitchDeg * 4294967296.0 / 360.0 );

		// [rc4l] SNAP the view interpolator to the camera we just set.
		//
		// R_SetupFrame interpolates the view between the previous tic and this one, so a camera moved
		// between frames is shown part of the way there -- and with the sim frozen for a capture it
		// may not arrive at all. The two renderers then disagree about where the camera is, which is
		// indistinguishable from a rendering fault: a matched GL/Vulkan pair taken at pitch -55 came
		// back with Vulkan looking at the sky and GL looking straight down the corridor, and the
		// difference was read as a sky bug rather than two different cameras.
		R_ResetViewInterpolation();
		mo->velx = mo->vely = mo->velz = 0;
		mo->PrevX = mo->x;
		mo->PrevY = mo->y;
		mo->PrevZ = mo->z;
		// Reported back at the precision it was asked for, so a caller can confirm it landed
		// where it meant to rather than half a unit away.
		FString body;
		body.Format( "{\"x\":%.3f,\"y\":%.3f,\"z\":%.3f,\"sector\":%d,\"angle\":%.4f,\"pitch\":%.4f}",
			FIXED2FLOAT( mo->x ), FIXED2FLOAT( mo->y ), FIXED2FLOAT( mo->z ),
			(int)( mo->Sector - sectors ),
			(double)mo->angle * 360.0 / 4294967296.0,
			(double)(signed int)mo->pitch * 360.0 / 4294967296.0 );
		SendOk( id, body.GetChars() );
	}
	else if ( cmd == "net.bandwidth" )
	{
		std::string op;
		GetStr( args, "op", op );
		if ( op == "reset" )
		{
			for ( int i = 0; i < 256; ++i ) { g_svcRecvBytes[i] = 0; g_svcRecvCount[i] = 0; }
			g_netStart = PerfClock::now();
			g_netStarted = true;
			SendOk( id, "{\"reset\":true}" );
			return;
		}
		double elapsed = g_netStarted ? ( MsSince( g_netStart, PerfClock::now() ) / 1000.0 ) : 0.0;
		unsigned long long total = 0;
		for ( int i = 0; i < 256; ++i ) total += g_svcRecvBytes[i];
		long topN = 12;
		GetInt( args, "top", topN );
		// Selection of the top-N commands by bytes (256 is tiny; no need for a real sort).
		bool used[256] = { false };
		std::string arr = "[";
		int listed = 0;
		for ( long k = 0; k < topN; ++k )
		{
			int best = -1;
			unsigned long long bestB = 0;
			for ( int i = 0; i < 256; ++i )
				if ( !used[i] && g_svcRecvBytes[i] > bestB ) { bestB = g_svcRecvBytes[i]; best = i; }
			if ( best < 0 ) break;
			used[best] = true;
			if ( listed ) arr += ",";
			arr += "{\"svc\":" + I( best ) + ",\"bytes\":" + I( (long long)g_svcRecvBytes[best] )
				+ ",\"count\":" + I( (long long)g_svcRecvCount[best] ) + "}";
			++listed;
		}
		arr += "]";
		std::string body = "{\"dir\":\"recv\",\"elapsed_s\":" + std::to_string( elapsed );
		body += ",\"total_bytes\":" + I( (long long)total );
		body += ",\"bytes_per_s\":" + std::to_string( elapsed > 0 ? (double)total / elapsed : 0.0 );
		body += ",\"top\":" + arr + "}";
		SendOk( id, body );
	}
	else
	{
		SendErr( id, std::string( "unknown command: " ) + cmd );
	}
}
