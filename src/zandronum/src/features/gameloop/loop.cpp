// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/gameloop/loop.h"
#include "features/dev-mode/devmode.h"   // [Doruk-Aksoy] fua_debug_steptic
#include "features/handoff/seam.h"
#include "features/handoff/effects.h"
#include "features/handoff/snapshot.h"
#include "features/handoff/gamethread.h"
#include "features/gameloop/computation/threadedtic_compute.h"
#include "features/gameloop/computation/oneworker_compute.h"
#include "features/jobs/jobs.h"   // [Doruk-Aksoy] LimitFrameWorkers
#include "features/gamecopy/gamecopy.h"
#include "features/gamecopy/seen.h"
#include "features/telemetry/telemetry.h"
#include "features/frame/framestall.h"   // [rc4l] DebugPlaysimStall
#include "features/tic-pacing/pacing.h"   // [Kaori-Chani] fua_tictime_report's measurement

#include <atomic>
#include <cstdint>

#include "am_map.h"
#include "c_console.h"
#include "c_cvars.h"
#include "c_dispatch.h"
#include "d_main.h"
#include "d_net.h"
#include "d_player.h"
#include "doomstat.h"
#include "g_game.h"
#include "i_system.h"
#include "menu/menu.h"
#include "features/net-session/netrole.h"   // [Doruk-Aksoy] zx::net::IsClient, IsServer
#include "s_sound.h"
#include "p_tick.h"   // [rc4l] p_NoInterpolate
#include "r_utility.h"   // [rc4l] r_NoInterpolate
#include "v_font.h"   // [rc4l] V_FontsForTic
#include "mcp_ticprof.h"   // [ForkUnderA] MCP_SimPreTic, MCP_TicProf_TicDone
#include "mcp_simtrace.h"  // [ForkUnderA] MCP_SimTrace_TicDone
#include "features/net-snapshot/ghostactor.h"   // [Kaori-Chani] the client census scope
#include "cl_main.h"   // [Doruk-Aksoy] CLIENT_GetPackets, at a frame's top or a take-back
#include "network.h"   // [Doruk-Aksoy] NETWORK_DeferPackets
#include "features/net-session/netrole.h"   // [Doruk-Aksoy] InClientMode, whether a take-back parses

// [rc4l] Runs each tic's playsim on the game thread while the main thread draws, wherever ComputeThreadedTic allows.
CVAR(Bool, fua_gamethread, true, CVAR_ARCHIVE)
// [Doruk-Aksoy] Experiment: a client's tics on the game thread too, as fua_gamethread runs single player's.
CVAR(Bool, fua_client_gamethread, false, CVAR_FUA_DEV_MODE)
// [Doruk-Aksoy] The frame's pools keep to one worker while the game thread's tics fall behind on their playsim, which every worker's memory traffic slows.
CVAR(Bool, fua_gamethread_oneworker, true, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)

// [Doruk-Aksoy] A frame's top waits for a tic about to finish while the game is behind (ComputeTakeBackWaitMs).
CVAR(Bool, fua_gamethread_wait, true, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)

extern bool singletics;
extern bool advancedemo;
extern gamestate_t wipegamestate;

// [Doruk-Aksoy] Hold the game between two tics, for a test that draws one moment at several fractions.
CVAR(Bool, fua_debug_holdtics, false, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)
// [Doruk-Aksoy] One tic let through the hold, for a test that holds each tic in turn.
static int g_stepTics = 0;
DIAG_ONLY_CCMD(fua_debug_steptic) { g_stepTics = 1; }

namespace zx { namespace gameloop {

int HoldTics(int due)
{
	const int run = ComputeHeldTics (fua_debug_holdtics, g_stepTics > 0, due);
	if (fua_debug_holdtics && run > 0) g_stepTics = 0;
	return run;
}

bool HoldingTics()
{
	return fua_debug_holdtics;
}

using namespace zx::handoff;

namespace {

G_TickerPart g_part;    // [rc4l] the tic in flight between its two halves
int g_startedAt = 0;  // [rc4l] the clock tic it started in, which the take-back and the frame's blend are both counted on
int64_t g_startedNs = 0;   // [rc4l] when it started, for handoff/show_delay
TicTimes g_ticTimes;   // [Doruk-Aksoy] whichever thread runs Playsim, the game thread or the main one with no tic in flight
std::atomic<double> g_expectedTicMs(0);   // [Doruk-Aksoy] what the next tic should take with its render copy scan, for the wait at a frame's top
int64_t g_drawnFromNs = 0;   // [Doruk-Aksoy] when the last frame beside a tic began to draw
int g_owed = 0;   // [Doruk-Aksoy] the tics due at its start that neither ran inline nor started, owed to its take-back
DrainWindow g_drain;   // [Doruk-Aksoy] whether owed tics are caught up at once or held (ComputeDrainOwed)
int g_threadedTics = 0, g_heldFrames = 0;   // [rc4l] for fua_gamethread_report
OneWorker g_oneWorker;   // [Doruk-Aksoy] whether the frame's pools keep to one worker (ComputeOneWorker)
int g_oneWorkerTics = 0, g_oneWorkerSpells = 0, g_oneWorkerTrials = 0;   // [Doruk-Aksoy] the tics started beside one worker, the times it switched on and the trials that decide it, for the report too
std::atomic<int64_t> g_lastPlaysimNs(0);   // [rc4l] the last tic's playsim, whichever thread ran it, for the inline catch-up's budget

void BeforeTic()
{
	ZX_SEAM("handoff/before_tic", Handoff);
	C_Ticker ();
	M_Ticker ();
	I_GetTime (true);
	MCP_SimPreTic (); // [ForkUnderA] tic-scheduled bridge actions (sim.cheatat); no-op unless FUA_MCP_BRIDGE
	// [rc4l] What the frames since the last tic saw, on the live map before the tic reads it, as bots do.
	zx::gamecopy::ApplySeen ();
	TakeSnapshot ();
}

void TickerBegin()
{
	ZX_SEAM("handoff/ticker_begin", Handoff);
	g_part = G_TickerBegin ();
	p_NoInterpolate = r_NoInterpolate;
	V_FontsForTic ();
}

// [rc4l] The playsim's tic, and when a frame draws it the render copy's scan at its end.
void PlaysimTic(bool drawn)
{
	ZX_SEAM("tic/playsim", GameThread);
	const int64_t start = zx::telemetry::NowNs ();
	zx::frame::DebugPlaysimStall ();
	// [Kaori-Chani] features/net-snapshot: the ticker's cost for the client's ghostframe line, the
	// playsim being the part of this tree's three-way G_Ticker the figure is about.
	{
		const zx::netsnapshot::CensusScope gtick( zx::netsnapshot::SNAPCENSUS_GTICKER );
		G_TickerPlaysim ();
	}
	g_lastPlaysimNs.store (zx::telemetry::NowNs () - start, std::memory_order_relaxed);
	// [rc4l] Found while the frames still draw, so the handoff takes only what changed.
	if (drawn) zx::gamecopy::ScanAtTicEnd ();
}

// [rc4l] A tic on the game thread, which a frame always draws.
void Playsim()
{
	const int64_t start = zx::telemetry::NowNs ();
	PlaysimTic (true);
	g_expectedTicMs.store (ComputeNextTicMs (g_ticTimes, (zx::telemetry::NowNs () - start) / 1e6), std::memory_order_relaxed);
}

void TickerEnd()
{
	ZX_SEAM("handoff/ticker_end", Handoff);
	// [rc4l] Whether the tic moved anything, given to the renderer only now: written from the game thread it froze a frame drawn beside the tic at the full blend, and the view lurched a tic and stepped back (queue #51).
	if (g_part.playsim) r_NoInterpolate = p_NoInterpolate;
	G_TickerEnd (g_part);
}

// [Doruk-Aksoy] A client's packets set aside beside the tic just taken back, and any since, parsed before its fill so a correction reaches the next frame.
void ParseAtTakeBack()
{
	if (!zx::net::InClientMode ()) return;
	ZX_ZONE ("handoff/takeback_parse");
	CLIENT_GetPackets ();
}

void AfterTic(bool drawn, bool takenBack = false)
{
	ZX_SEAM("handoff/after_tic", Handoff);
	MCP_TicProf_TicDone ();
	zx::telemetry::TicMark ();
	MCP_SimTrace_TicDone ();
	gametic++;
	DrainEffects ();
	// [Kaori-Chani] features/net-snapshot: the per-tic NetUpdate, which the ghostframe line
	// reports beside the parse so a client's send cost reads apart from its receive.
	{
		const zx::netsnapshot::CensusScope netupd( zx::netsnapshot::SNAPCENSUS_NETUPDATE );
		ZX_ZONE ("handoff/net_update");   // [Doruk-Aksoy] the input and the client's send, timed apart from the fill
		NetUpdate ();	// check for new console commands
	}
	// [Doruk-Aksoy] Where an inline client's next frame top would parse: after the tic's gametic and send.
	if (takenBack) ParseAtTakeBack ();
	// [rc4l] The render copy of what this tic left, before any frame draws beside the next; a tic no frame draws leaves it to the next, which takes every change since.
	if (drawn) zx::gamecopy::FillMap ();
}

// [rc4l] Whether the next tic's playsim may run on the game thread now.
bool ThreadedWith(bool enabled)
{
	const ThreadedTicIn in = { enabled, gamestate == GS_LEVEL, wipegamestate != gamestate || D_WipeRunning(),
		automapactive, menuactive != MENU_Off || ConsoleState != c_up, paused != 0, advancedemo, singletics, zx::gamecopy::CopyCheckOn(),
		setmodeneeded || setsizeneeded };
	return ComputeThreadedTic(in);
}

// [Doruk-Aksoy] A client asks fua_client_gamethread too, so switching it off ends the threaded run at the next take-back.
bool ThreadedNow()
{
	return ThreadedWith (ComputeGameThreadEnabled (fua_gamethread, zx::net::IsClient (), fua_client_gamethread));
}

// [Doruk-Aksoy] The frame's pools given back every worker, for a frame whose tics run inline.
void WorkersForInline()
{
	ComputeOneWorkerInline (g_oneWorker);
	zx::jobs::LimitFrameWorkers (-1);
}

// [Doruk-Aksoy] The frame's pools sized for the tic about to start on the game thread.
void WorkersForStart()
{
	if (!fua_gamethread_oneworker) g_oneWorker = OneWorker ();
	const bool was = g_oneWorker.on, tried = g_oneWorker.trying;
	const TicStart start = { g_startedAt, gametic, g_lastPlaysimNs.load (std::memory_order_relaxed) / 1e6, zx::telemetry::NowNs () / 1e6 };
	const bool one = fua_gamethread_oneworker && ComputeOneWorker (g_oneWorker, start);
	ZX_COUNT ("handoff/one_worker", "tics", one ? 1 : 0);
	if (one) g_oneWorkerTics++;
	if (g_oneWorker.on && !was) g_oneWorkerSpells++;
	if (g_oneWorker.trying && !tried) g_oneWorkerTrials++;
	zx::jobs::LimitFrameWorkers (one ? 1 : -1);
}

// [rc4l] The tic in flight taken back: its second half and the handoff's work after it, the frame's blend counted from this tic boundary, where its copy starts showing.
// [Doruk-Aksoy] Filled here only when told, since a frame taking it back fills once after any catch-up tics, not once for each.
void FinishTic(bool fill)
{
	// [rc4l] From a tic's start on the game thread to its picture and sounds coming out, a tic later than inline.
	static const zx::telemetry::Counter showDelay = zx::telemetry::Register(zx::telemetry::CounterSpec{ "handoff/show_delay", "ms", zx::telemetry::CounterKind::Time, 0 });
	WaitForGameThread ();
	zx::telemetry::Region (showDelay, g_startedNs, zx::telemetry::NowNs ());
	SetGameRunning (false);
	TakeBack ();
	// [Doruk-Aksoy] A client's packet waits for the next tic's start, carrying the take-back parse's acks with that tic's move.
	CLIENT_HoldTicSend (true);
	TickerEnd ();
	CLIENT_HoldTicSend (false);
	// [Kaori-Chani] features/net-snapshot: the fill below reads the tic the next line saves.
	SetTakeBackFill (fill);
	AfterTic (fill, true);
	SetTakeBackFill (false);
	I_GetTime (true);
	// [rc4l] The tic's sounds start now, on the boundary its picture starts showing on.
	S_RunDeferredSounds ();
	S_UpdateSounds (players[consoleplayer].camera);	// move positional sounds
}

// [rc4l] Inline tics run to catch up, then their sounds moved and the music fed, as TryRunTics does after its tics.
void CatchUp(int tics)
{
	if (tics <= 0) return;
	while (tics-- > 0) RunTic (ComputeTicDrawn (tics));
	S_UpdateSounds (players[consoleplayer].camera);	// move positional sounds
}

// [Doruk-Aksoy] A frame drawn beside the tic in flight, timed for the next one's top.
void DrawBesideTic()
{
	g_drawnFromNs = zx::telemetry::NowNs ();
	D_DisplayBesideTic ();
}

// [Doruk-Aksoy] Whether the tic in flight has finished, waited for at a frame's top where drawing another frame first would cost the game more.
bool FinishedAtFrameTop()
{
	if (GameThreadDone () || !fua_gamethread_wait) return GameThreadDone ();
	const int64_t now = zx::telemetry::NowNs ();
	const bool behind = g_owed > 0 || I_GetTime (false) > g_startedAt;
	const double wait = ComputeTakeBackWaitMs (behind, (now - g_startedNs) / 1e6, g_expectedTicMs.load (std::memory_order_relaxed), (now - g_drawnFromNs) / 1e6);
	if (wait <= 0) return false;
	ZX_ZONE ("handoff/takeback_wait");
	return WaitForGameThread (wait);
}

} // namespace

void RunTic(bool drawn)
{
	BeforeTic ();
	{
		ZX_ZONE ("sim/gticker"); // [rc4l] the whole tic in features/telemetry, which perf.ticprof reads too
		TickerBegin ();
		if (g_part.playsim)
		{
			NoteGameThread ();   // [rc4l] an inline tic's thread is the main one
			SetGameRunning (true);
			PlaysimTic (drawn);
			SetGameRunning (false);
		}
		TickerEnd ();
	}
	AfterTic (drawn);
}

void FinishInFlight()
{
	if (TicInFlight ()) FinishTic (true);
}

// [Doruk-Aksoy] Features below the game loop finish the tic in flight through the handoff.
static const bool g_bTicFinisherInstalled = (SetTicFinisher (&FinishInFlight), true);

bool GameThreadFrame()
{
	// [Kaori-Chani] Measured from here as well as from TryRunTics, which a threaded frame returns
	// before reaching, so the report covers the loop a default client actually runs.
	zx::ticpacing::Tick ((unsigned int)gametic);

	bool tookBack = false;
	if (TicInFlight ())
	{
		ServeAsks ();
		const bool finished = FinishedAtFrameTop ();
		const int now = I_GetTime (false);
		if (!ComputeTakeBackDue (finished, now, g_startedAt, g_owed))
		{
			// [rc4l] A frame beside the tic, from the copy and the HUD the handoff recorded, positions held when the tic runs past its boundary.
			if (ComputeHeldFrame (finished, now, g_startedAt)) { ZX_COUNT ("handoff/held_frames", "frames", 1); g_heldFrames++; }
			DrawBesideTic ();
			return true;
		}
		// [Doruk-Aksoy] Its fill waits for the frame's own, after Net_TicsDue reads the clock and any catch-up tic runs: a DnD client paid two 13 ms fills in such a frame, which ran past the next tic's slot and owed a tic again, every other tic inline.
		FinishTic (false);
		tookBack = true;
	}
	const int owed = g_owed;
	g_owed = 0;
	if (!ThreadedNow ())
	{
		WorkersForInline ();
		if (tookBack) { zx::gamecopy::FillMap (); D_RunHandoffWork (); }
		return false;
	}

	// [rc4l] The handoff: input and the clock, the catch-up tics that fit kInlineCatchUpMs inline, then the frame's view of the game and the next tic started; the rest wait for the game thread, a handoff each, with frames drawn beside them.
	// [Doruk-Aksoy] Fua_debug_holdtics runs no tic while frames go on, the last tic's motion kept, unlike a pause.
	const int due = HoldTics (ComputeDueWithOwed (Net_TicsDue (), owed));
	ZX_COUNT ("handoff/backlog_tics", "tics", due);
	const int inlineTics = ComputeInlineCatchUp (due - 1, g_lastPlaysimNs.load (std::memory_order_relaxed) / 1e6, kInlineCatchUpMs);
	ZX_COUNT ("handoff/inline_catchup", "tics", inlineTics);
	CatchUp (inlineTics);
	// [Doruk-Aksoy] The handoff's work after the frame's one fill, as it ran after the take-back's: its RPCs read the client's mirrors, which GhostFrame places only in a fill.
	if (tookBack) { zx::gamecopy::FillMap (); D_RunHandoffWork (); }
	if (due >= 1 && ThreadedNow ())
	{
		D_PrepareDisplay (false);
		BeforeTic ();
		TickerBegin ();
		// [Doruk-Aksoy] A client's move goes as its tic starts, as inline, not at the take-back a tic later.
		if (zx::net::IsClient ()) CLIENT_SendTicPacket ();
		if (g_part.playsim && ThreadedNow ())
		{
			g_startedAt = I_GetTime (false);
			WorkersForStart ();
			g_startedNs = zx::telemetry::NowNs ();
			g_owed = ComputeOwedAfterStart (due, inlineTics);
			ZX_COUNT ("handoff/owed_tics", "tics", g_owed);
			// [Doruk-Aksoy] A catch-up that gains nothing is held, its tics taken back once a slot as before, since a Complex Doom client held one tic behind fell from 68-79 fps to 52 with nearly every frame filling.
			if (!ComputeDrainOwed (g_drain, g_owed)) { ZX_COUNT ("handoff/owed_held", "tics", g_owed); g_owed = 0; }
			ZX_COUNT ("handoff/threaded_tics", "tics", 1);
			g_threadedTics++;
			SetGameRunning (true);
			StartOnGameThread (Playsim);
			DrawBesideTic ();
			return true;
		}
		if (g_part.playsim)
		{
			NoteGameThread ();
			SetGameRunning (true);
			Playsim ();
			SetGameRunning (false);
		}
		TickerEnd ();
		AfterTic (true);
		S_UpdateSounds (players[consoleplayer].camera);	// move positional sounds
	}
	else
	{
		CatchUp (due >= 1 ? 1 : 0);
	}
	D_PrepareDisplay (false);
	D_DisplayBesideTic ();
	return true;
}

bool ClientThreadedFrame(bool inGame)
{
	zx::gamecopy::SetClientTicsThreaded (fua_client_gamethread);
	const bool threaded = ComputeClientThreadedFrame (fua_client_gamethread, inGame, TicInFlight ());
	if (!threaded) WorkersForInline ();   // [Doruk-Aksoy] such a frame never reaches GameThreadFrame
	return threaded;
}

void ClientPacketsAtFrameTop(bool inGame)
{
	switch (ComputeClientPacketRead (inGame, TicInFlight ()))
	{
	case ClientPacketRead::Parse: CLIENT_GetPackets (); break;
	case ClientPacketRead::Defer: NETWORK_DeferPackets (); break;
	case ClientPacketRead::None: break;
	}
}

bool TicsRunThreaded()
{
	// [Doruk-Aksoy] A client and a server keep the net layer's backlog, threaded or not, since the server paces their tics.
	return ComputeTicsRunThreaded (ThreadedWith (fua_gamethread), zx::net::IsClient (), zx::net::IsServer ());
}

int ThreadedTics()
{
	return g_threadedTics;
}

int HeldFrames()
{
	return g_heldFrames;
}

int OneWorkerTics()
{
	return g_oneWorkerTics;
}

int OneWorkerSpells()
{
	return g_oneWorkerSpells;
}

int OneWorkerTrials()
{
	return g_oneWorkerTrials;
}

double OneWorkerShare()
{
	return g_oneWorker.share;
}

void FrameBegins()
{
	SetMainInHandoff (false);
}

void FrameEnds()
{
	SetMainInHandoff (true);
}

}} // namespace zx::gameloop

// [rc4l] How many tics ran on the game thread and how many frames beside one held positions, since the start.
DIAG_ONLY_CCMD(fua_gamethread_report)
{
	Printf ("game thread: %d tics on its own thread, %d frames held, %llu calls asked of the main thread, %d tics beside one worker in %d spells after %d trials, the last's tics taking %.2f of their time beside all\n", zx::gameloop::ThreadedTics (),
		zx::gameloop::HeldFrames (), (unsigned long long)zx::handoff::AsksServed (), zx::gameloop::OneWorkerTics (), zx::gameloop::OneWorkerSpells (), zx::gameloop::OneWorkerTrials (), zx::gameloop::OneWorkerShare ());
}
