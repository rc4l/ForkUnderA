// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The handoff loop: each tic is the handoff's work before it, the playsim's tic on the schedule fua_gamethread picks, and the handoff's work after it, every part a seam.

#ifndef ZX_GAMELOOP_LOOP_H
#define ZX_GAMELOOP_LOOP_H

namespace zx { namespace gameloop {

// [rc4l] One tic as TryRunTics runs it: the console and menu tickers, tic-scheduled RPCs and the seen bits before it, G_Ticker's halves around the playsim, and the profiler, trace, gametic, input and, when a frame draws it (drawn), render copy after it.
void RunTic(bool drawn);

// [rc4l] fua_gamethread's single-player frame: a tic's playsim started on the game thread, a frame drawn beside one in flight, or the one in flight taken back on its boundary; false when this frame runs inline instead.
bool GameThreadFrame();
// [Doruk-Aksoy] Whether a client's frame takes GameThreadFrame (fua_client_gamethread), given it is in the game.
bool ClientThreadedFrame(bool inGame);
// [Doruk-Aksoy] A client's packets at this frame's top: parsed, or set aside with their arrival beside a tic in flight, whose take-back parses them before its fill.
void ClientPacketsAtFrameTop(bool inGame);
// [Doruk-Aksoy] The tics of `due` a frame runs under fua_debug_holdtics, in either loop, a step asked for used up by the one it lets through.
int HoldTics(int due);
// [Doruk-Aksoy] Whether fua_debug_holdtics holds the game, so the inline loop runs no tic it would have waited for.
bool HoldingTics();
// [rc4l] Takes a tic in flight back, waiting for it, before a quit or anything else that needs the game.
void FinishInFlight();
// [rc4l] The tics run on the game thread and the frames beside one that held positions, since the start.
int ThreadedTics();
int HeldFrames();
// [Doruk-Aksoy] The tics started while the frame's pools kept to one worker, the times that switched on, and the trials that decide it.
int OneWorkerTics();
int OneWorkerSpells();
int OneWorkerTrials();
// [Doruk-Aksoy] The last whole trial's time beside one worker over its time beside them all, 0 before the first.
double OneWorkerShare();
// [rc4l] Whether this frame's tics run on the game thread, which NetUpdate holds the input made ahead to (ComputeTicBacklogLimit).
bool TicsRunThreaded();

// [rc4l] Marks the main thread drawing a frame (false) or back in the handoff (true), so a seam that only the handoff may enter counts a frame's touch of game data.
void FrameBegins();
void FrameEnds();

}} // namespace zx::gameloop

#endif // ZX_HANDOFF_LOOP_H
