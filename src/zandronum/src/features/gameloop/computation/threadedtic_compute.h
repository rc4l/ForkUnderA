// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] When a tic's playsim runs on the game thread rather than inline: only a level, with nothing up that reads the game every frame or must not wait a tic.

#ifndef ZX_THREADEDTIC_COMPUTE_H
#define ZX_THREADEDTIC_COMPUTE_H

namespace zx { namespace gameloop {

// [rc4l] What decides a tic's schedule.
struct ThreadedTicIn
{
	bool enabled;        // [rc4l] fua_gamethread, and for a client fua_client_gamethread (ComputeGameThreadEnabled)
	bool inLevel;        // [rc4l] gamestate is GS_LEVEL
	bool wipePending;    // [rc4l] a wipe starts or runs, which holds the tics back
	bool automap;        // [rc4l] the automap, which draws the live map every frame
	bool menuOrConsole;  // [rc4l] a menu or the console is up, where tics pause anyway
	bool paused;
	bool advanceDemo;    // [rc4l] the demo loop moves on, which loads a level
	bool singleTics;
	bool copyCheck;      // [rc4l] fua_copy_check, which holds the copy to the live game every frame
	bool resizePending;  // [rc4l] a screen mode or view size change, which waits for a frame with no tic in flight
};

// [rc4l] Whether the next tic's playsim may run on the game thread.
inline bool ComputeThreadedTic(const ThreadedTicIn &in)
{
	return in.enabled && in.inLevel && !in.wipePending && !in.automap && !in.menuOrConsole && !in.paused &&
		!in.advanceDemo && !in.singleTics && !in.copyCheck && !in.resizePending;
}

// [rc4l] Whether a tic started in clock tic `startedAt` is taken back now, at clock tic `now`: it has finished and a later clock tic has come, so its result starts showing on a tic boundary, where the frame's blend is anchored, never part way through the slot it started in.
// [Doruk-Aksoy] Tics still owed from its start take it back as soon as it finishes, since one take-back a slot never drains a backlog the inline budget left.
inline bool ComputeTakeBackDue(bool finished, int now, int startedAt, int owed)
{
	return finished && (now > startedAt || owed > 0);
}

// [Doruk-Aksoy] The last tic's time on the game thread.
struct TicTimes
{
	double lastMs = 0;
};

// [Doruk-Aksoy] A finished tic's time taken in, and the time the next should take: that of the tic before the finished one, since monsters act on even tics apart and a fight's costs repeat every second tic (correlation 0.75 to 0.84 on Sunder MAP11 with Complex Doom) where the last tic's told nothing.
inline double ComputeNextTicMs(TicTimes &times, double ticMs)
{
	const double next = times.lastMs;
	times.lastMs = ticMs;
	return next;
}

// [Doruk-Aksoy] How far a tic may run past its expected time and still be waited for.
const double kTakeBackWaitSlackMs = 2.0;

// [Doruk-Aksoy] The milliseconds a frame's top waits for the tic in flight instead of drawing another frame first: only with the game behind, and only where the tic should finish within half a frame, since one that just missed a 20 ms frame's top was taken back at the next and a 20 ms playsim ran 25 tics a second.
inline double ComputeTakeBackWaitMs(bool behind, double elapsedMs, double expectedMs, double frameMs)
{
	const double left = expectedMs - elapsedMs;
	if (!behind || expectedMs <= 0 || left < -kTakeBackWaitSlackMs) return 0;
	const double wait = (left > 0 ? left : 0) + kTakeBackWaitSlackMs;
	return wait * 2 <= frameMs ? wait : 0;
}

// [Doruk-Aksoy] The tics a frame found due that neither ran inline nor started on the game thread, owed to the next take-back.
inline int ComputeOwedAfterStart(int due, int inlineTics)
{
	const int owed = due - 1 - inlineTics;
	return owed > 0 ? owed : 0;
}

// [Doruk-Aksoy] The tics due at a take-back: the net layer's count, or the tics owed from the last start when more, since Net_TicsDue counts only the time passed and one tic of its backlog.
inline int ComputeDueWithOwed(int netDue, int owed)
{
	return owed > netDue ? owed : netDue;
}

// [Doruk-Aksoy] Threaded starts a catch-up window spans, those owing tics that make one stuck, the starts a first hold waits before trying again, and the most times a failed retry doubles it.
static const int kDrainWindowStarts = 35;
static const int kDrainStuckStarts = 28;
static const int kDrainRetryStarts = 175;
static const int kDrainMaxDoublings = 3;

// [Doruk-Aksoy] Whether owed tics start at their take-back: a window's starts, those owing, and the tics owed; the last window's two; a hold's starts and length; and the holds since the backlog last cleared.
struct DrainWindow
{
	int starts = 0, owedStarts = 0, sum = 0;
	int lastOwedStarts = 0, lastSum = 0;
	bool held = false;
	int heldStarts = 0, holdStarts = 0;
	int holds = 0;
};

// [Doruk-Aksoy] Whether a start's owed tics are caught up at once, held where two windows in a row owe at most starts with no fall in the tics owed, as a game thread kept busy then costs every frame a fill for no gain, and tried again after a hold that doubles with each failed retry until a window owes little.
inline bool ComputeDrainOwed(DrainWindow & w, int owed)
{
	if (w.held)
	{
		if (++w.heldStarts < w.holdStarts)
			return false;
		const int holds = w.holds;
		w = DrainWindow();
		w.holds = holds;
	}
	++w.starts;
	w.sum += owed;
	if (owed > 0)
		++w.owedStarts;
	if (w.starts >= kDrainWindowStarts)
	{
		const bool stuck = (w.owedStarts >= kDrainStuckStarts) && (w.lastOwedStarts >= kDrainStuckStarts)
			&& (w.sum >= w.lastSum);
		if (w.owedStarts < kDrainStuckStarts)
			w.holds = 0;
		w.lastOwedStarts = w.owedStarts;
		w.lastSum = w.sum;
		w.starts = w.owedStarts = w.sum = 0;
		if (stuck)
		{
			w.held = true;
			w.heldStarts = 0;
			w.holdStarts = kDrainRetryStarts << (w.holds < kDrainMaxDoublings ? w.holds : kDrainMaxDoublings);
			++w.holds;
			return false;
		}
	}
	return owed > 0;
}

// [rc4l] Whether a frame drawn at clock tic `now` holds positions, its tic due back and not finished.
inline bool ComputeHeldFrame(bool finished, int now, int startedAt)
{
	return !finished && now > startedAt;
}

// [rc4l] The most tics of input made ahead of the game while its tics run on the game thread, so an overloaded game slows rather than answering the player later and later; the net layer's own limit, BACKUPTICS/2-1, was a second of input.
const int kThreadedTicBacklog = 3;

// [Doruk-Aksoy] Whether this machine's tics run on the game thread: a client or a server keeps the net layer's backlog even when its tics run threaded, since the server paces them.
inline bool ComputeTicsRunThreaded(bool threadedNow, bool client, bool server)
{
	return threadedNow && !client && !server;
}

// [rc4l] How many tics of input may be made ahead of the game: the net layer's limit, held to kThreadedTicBacklog while tics run threaded.
inline int ComputeTicBacklogLimit(int netLimit, bool threaded)
{
	return threaded && kThreadedTicBacklog < netLimit ? kThreadedTicBacklog : netLimit;
}

// [rc4l] The milliseconds of owed tics a threaded frame may run inline before the rest go to the game thread one a handoff.
const double kInlineCatchUpMs = 6.0;

// [rc4l] How many of `owed` catch-up tics a frame runs inline, each costing about lastTicMs: as many as fit budgetMs, all when no tic has been timed yet, none when one alone would not fit, so cheap tics drain at once and an expensive one never stalls a frame.
inline int ComputeInlineCatchUp(int owed, double lastTicMs, double budgetMs)
{
	if (owed <= 0) return 0;
	if (lastTicMs <= 0.0) return owed;
	const int fit = (int)(budgetMs / lastTicMs);
	return fit < owed ? fit : owed;
}

// [rc4l] Whether a frame draws the tic a batch runs with `ticsAfter` more to come in it: only the last, so the tics before it leave the render copy's scan and fill to that one.
inline bool ComputeTicDrawn(int ticsAfter)
{
	return ticsAfter <= 0;
}

// [Doruk-Aksoy] The tics a frame runs of `due` while fua_debug_holdtics holds the game: none, or one when a step was asked for.
inline int ComputeHeldTics(bool hold, bool stepAsked, int due)
{
	if (!hold) return due;
	return stepAsked && due > 0 ? 1 : 0;
}

// [Doruk-Aksoy] Whether a client's frame takes the game-thread schedule: switched on and in the game, or a tic still in flight to take back.
inline bool ComputeClientThreadedFrame(bool enabled, bool inGame, bool ticInFlight)
{
	return ticInFlight || (enabled && inGame);
}

// [Doruk-Aksoy] Whether tics may start on the game thread: fua_gamethread, and for a client fua_client_gamethread too, so switching it off ends the threaded run at the next take-back.
inline bool ComputeGameThreadEnabled(bool gameThread, bool client, bool clientGameThread)
{
	return gameThread && (!client || clientGameThread);
}

// [Doruk-Aksoy] What a client does with the server's packets at a frame's top.
enum class ClientPacketRead
{
	None,    // [Doruk-Aksoy] not in the game yet, so they wait on the socket
	Parse,   // [Doruk-Aksoy] parsed now, as an inline client always does
	Defer,   // [Doruk-Aksoy] a tic in flight: set aside with their arrival, parsed at its take-back
};

// [Doruk-Aksoy] In the game, a client parses at a frame's top unless a tic is in flight, which would see the world change under it.
inline ClientPacketRead ComputeClientPacketRead(bool inGame, bool ticInFlight)
{
	if (!inGame) return ClientPacketRead::None;
	return ticInFlight ? ClientPacketRead::Defer : ClientPacketRead::Parse;
}

}} // namespace zx::gameloop

#endif // ZX_THREADEDTIC_COMPUTE_H
