// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] When the frame's pools drop to one worker beside the game thread's tics: once a playsim over a tic's budget keeps losing tics, until it has room for what the other workers cost it.

#ifndef ZX_ONEWORKER_COMPUTE_H
#define ZX_ONEWORKER_COMPUTE_H

namespace zx { namespace gameloop {

// [Doruk-Aksoy] A tic's time, and what a threaded tic costs on top of its playsim: the wait for a frame's top to take it back and the handoff, 3.6 to 4.8 ms on a Ryzen 7 2700.
const double kTicSlotMs = 1000.0 / 35;
const double kTicHandoffMs = 4.5;
// [Doruk-Aksoy] The playsim's cost beside every worker over its cost beside one, at most 1.24 on that machine (Chillax MAP13 with Complex Doom).
const double kAllWorkersCost = 1.25;
// [Doruk-Aksoy] The least of a losing window its playsims must fill, so tics lost to long frames, which fewer workers would lengthen, never count.
const double kLosingPlaysimShare = 2.0 / 3;
// [Doruk-Aksoy] The clock tics a window spans, the windows in a row that switch either way, the windows a switch back must last, and the most times one that did not doubles the next wait.
const int kPaceWindowSlots = 35;
const int kPaceWindows = 2;
const int kPaceRetryWindows = 10;
const int kPaceMaxDoublings = 3;

// [Doruk-Aksoy] A tic as it starts on the game thread: the clock tic, the game's, and the last tic's playsim.
struct TicStart
{
	int clock, gametic;
	double playsimMs;
};

// [Doruk-Aksoy] Whether one worker is on; the open window's first start and the playsims timed in it; the windows in a row for switching; and the windows since a switch back with the doublings it left.
struct OneWorker
{
	bool on = false;
	bool open = false;
	int clock = 0, gametic = 0, timed = 0;
	double playsimMs = 0;
	int inRow = 0;
	int sinceOff = kPaceRetryWindows, doublings = 0;
};

// [Doruk-Aksoy] Whether a window lost tics to the playsim: fewer run than the clock counted, so a game steadily behind never counts, with the playsim over what a slot leaves it and filling most of the window.
inline bool ComputeLosingTics(int slots, int tics, double playsimMs)
{
	return tics < slots && playsimMs + kTicHandoffMs > kTicSlotMs &&
		playsimMs * tics >= kLosingPlaysimShare * slots * kTicSlotMs;
}

// [Doruk-Aksoy] Whether a playsim timed beside one worker would still fit its slot beside them all.
inline bool ComputeRoomForWorkers(double playsimMs)
{
	return playsimMs * kAllWorkersCost + kTicHandoffMs <= kTicSlotMs;
}

// [Doruk-Aksoy] Whether the frame's pools keep to one worker from this start on.
inline bool ComputeOneWorker(OneWorker &s, const TicStart &start)
{
	if (s.open)
	{
		s.playsimMs += start.playsimMs;
		++s.timed;
		const int slots = start.clock - s.clock;
		if (slots < kPaceWindowSlots) return s.on;
		const double playsimMs = s.playsimMs / s.timed;
		const bool counts = s.on ? ComputeRoomForWorkers(playsimMs) : ComputeLosingTics(slots, start.gametic - s.gametic, playsimMs);
		s.inRow = counts ? s.inRow + 1 : 0;
		if (!s.on && s.sinceOff < kPaceRetryWindows) ++s.sinceOff;
		if (s.inRow >= (s.on ? kPaceWindows << s.doublings : kPaceWindows))
		{
			if (s.on) s.sinceOff = 0;
			else if (s.sinceOff >= kPaceRetryWindows) s.doublings = 0;
			else if (s.doublings < kPaceMaxDoublings) ++s.doublings;
			s.on = !s.on;
			s.inRow = 0;
		}
	}
	s.open = true;
	s.clock = start.clock;
	s.gametic = start.gametic;
	s.timed = 0;
	s.playsimMs = 0;
	return s.on;
}

// [Doruk-Aksoy] A frame whose tics run inline ends the window, since what it timed no longer runs beside the workers; one worker stays on for when the game thread is back.
inline void ComputeOneWorkerInline(OneWorker &s)
{
	s.open = false;
	s.inRow = 0;
}

}} // namespace zx::gameloop

#endif // ZX_ONEWORKER_COMPUTE_H
