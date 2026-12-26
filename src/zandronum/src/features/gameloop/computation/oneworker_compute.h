// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] When the frame's pools drop to one worker beside the game thread's tics: once a playsim over a tic's budget keeps losing tics and a trial finds they come faster so, until it has room for what the other workers cost it.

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
// [Doruk-Aksoy] A trial's tics, swapped between one worker and all in blocks this long, which leave a fight's own swings a standard deviation of 0.02 to 0.03 in the result where 80 tics left 0.04 and comparing the 40 tics before a switch with the 40 after far more (Sunder MAP11 with Complex Doom).
const int kTrialTics = 160;
const int kTrialBlockTics = 4;
// [Doruk-Aksoy] The most a trial's tics beside one worker may take of those beside all to keep it, between a Ryzen 7 2700's, which passed 0.9 at 0.89 only on a third and a fourth trial of 80 tics, and a Ryzen 9 3950X's mean of 0.94, too little for the frames it costs.
const double kTrialGain = 0.92;
// [Doruk-Aksoy] How far over a slot the trial's tics beside all the workers must run for it to tell anything, since a game that keeps up starts one a slot either way.
const double kTrialBehind = 1.02;

// [Doruk-Aksoy] A tic as it starts on the game thread: the clock tic, the game's, the last tic's playsim, and the wall clock.
struct TicStart
{
	int clock, gametic;
	double playsimMs, ms;
};

// [Doruk-Aksoy] Whether one worker is on; the open window's first start and the playsims timed in it; the windows in a row for switching; the windows since a switch back with the doublings it left; and the trial's starts, the last one's time and its tics' time beside all the workers and beside one, with the last whole one's share of the two, the windows a failed one leaves to wait and the failures in a row.
struct OneWorker
{
	bool on = false;
	bool open = false;
	int clock = 0, gametic = 0, timed = 0;
	double playsimMs = 0;
	int inRow = 0;
	int sinceOff = kPaceRetryWindows, doublings = 0;
	bool trying = false;
	int trialStarts = 0;
	double trialMs = 0, allMs = 0, oneMs = 0, share = 0;
	int hold = 0, failures = 0;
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

// [Doruk-Aksoy] Whether a trial's tic runs beside one worker: one block, two beside all, one again and so on, so a load that climbs or falls weighs on both alike.
inline bool ComputeTrialOne(int tic)
{
	const int block = tic / kTrialBlockTics % 4;
	return block == 0 || block == 3;
}

// [Doruk-Aksoy] What a trial's end does: one worker kept where its tics came clearly faster, no verdict where the game kept up beside them all, or a wait before the next that doubles with each failure.
inline void ComputeTrialVerdict(OneWorker &s)
{
	s.trying = false;
	s.share = s.oneMs / s.allMs;
	if (s.allMs <= kTrialBehind * kTicSlotMs * (kTrialTics / 2)) return;
	if (s.share <= kTrialGain)
	{
		s.on = true;
		s.failures = 0;
		if (s.sinceOff >= kPaceRetryWindows) s.doublings = 0;
		else if (s.doublings < kPaceMaxDoublings) ++s.doublings;
		return;
	}
	s.hold = kPaceRetryWindows << s.failures;
	if (s.failures < kPaceMaxDoublings) ++s.failures;
}

// [Doruk-Aksoy] A trial's next start: the tic before it timed start to start, so what the handoff waits for longer frames counts too.
inline bool ComputeTrial(OneWorker &s, double ms)
{
	if (s.trialStarts > 0) (ComputeTrialOne(s.trialStarts - 1) ? s.oneMs : s.allMs) += ms - s.trialMs;
	s.trialMs = ms;
	if (s.trialStarts < kTrialTics) return ComputeTrialOne(s.trialStarts++);
	ComputeTrialVerdict(s);
	return s.on;
}

// [Doruk-Aksoy] Whether the frame's pools keep to one worker from this start on.
inline bool ComputeOneWorker(OneWorker &s, const TicStart &start)
{
	if (s.trying)
	{
		const bool one = ComputeTrial(s, start.ms);
		if (s.trying) return one;
		s.open = false;
	}
	if (s.open)
	{
		s.playsimMs += start.playsimMs;
		++s.timed;
		const int slots = start.clock - s.clock;
		if (slots < kPaceWindowSlots) return s.on;
		const double playsimMs = s.playsimMs / s.timed;
		const bool counts = s.on ? ComputeRoomForWorkers(playsimMs) : s.hold == 0 && ComputeLosingTics(slots, start.gametic - s.gametic, playsimMs);
		s.inRow = counts ? s.inRow + 1 : 0;
		if (!s.on && s.sinceOff < kPaceRetryWindows) ++s.sinceOff;
		if (s.hold > 0) --s.hold;
		if (s.inRow >= (s.on ? kPaceWindows << s.doublings : kPaceWindows))
		{
			s.inRow = 0;
			if (!s.on)
			{
				s.trying = true;
				s.trialStarts = 0;
				s.allMs = s.oneMs = 0;
				return ComputeTrial(s, start.ms);
			}
			s.on = false;
			s.sinceOff = 0;
		}
	}
	s.open = true;
	s.clock = start.clock;
	s.gametic = start.gametic;
	s.timed = 0;
	s.playsimMs = 0;
	return s.on;
}

// [Doruk-Aksoy] A frame whose tics run inline ends the window and any trial, since what they timed no longer runs beside the workers; one worker stays on for when the game thread is back.
inline void ComputeOneWorkerInline(OneWorker &s)
{
	s.open = s.trying = false;
	s.inRow = 0;
}

}} // namespace zx::gameloop

#endif // ZX_ONEWORKER_COMPUTE_H
