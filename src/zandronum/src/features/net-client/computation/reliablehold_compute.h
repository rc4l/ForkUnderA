// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

// [Kaori-Chani] How long a client's reliable packets wait for an earlier one still missing, and the
// sound commands they carry, over one report window.

#ifndef ZX_RELIABLEHOLD_COMPUTE_H
#define ZX_RELIABLEHOLD_COMPUTE_H

#include <vector>

namespace zx { namespace netclient {

// [Kaori-Chani] The sound commands a window counts apart: one-shots, loop starts, stops, and a
// volume or pitch change.
enum HeldSoundKind { kHeldOneShot, kHeldLoopStart, kHeldStop, kHeldLevel, kHeldSoundKinds };

// [Kaori-Chani] A sound start's kind by its channel: a loop's start when it carries loopFlag.
HeldSoundKind ComputeStartSoundKind(int channel, int loopFlag);

// [Kaori-Chani] Whether a reliable packet arriving with this sequence waits for an earlier one.
bool ComputeReliableWaits(long sequence, long lastParsed);

// [Kaori-Chani] How long a packet waited by its parse at nowMS: from its arrival when it waited.
unsigned int ComputeWaitedMS(bool bWaited, unsigned int arrivalMS, unsigned int nowMS);

// [Kaori-Chani] A window's running counts, from its start, the first drain it saw.
struct ReliableHoldWindow
{
	bool bStarted = false;
	unsigned int startMS = 0;
	bool bHolding = false;
	unsigned int holdingSinceMS = 0;
	unsigned int holdingMS = 0;
	unsigned int packets = 0;
	unsigned int holds = 0;
	unsigned int heldMS = 0;
	unsigned int longestMS = 0;
	unsigned int sounds[kHeldSoundKinds] = {};
	std::vector<unsigned int> soundHeldMS[kHeldSoundKinds];
};

// [Kaori-Chani] A reliable packet parsed, with its wait when it waited for an earlier one.
void ComputeNotePacketParsed(ReliableHoldWindow &w, bool bWaited, unsigned int waitedMS);

// [Kaori-Chani] A sound command parsed, counted only from a reliable packet, with that packet's
// wait.
void ComputeNoteHeldSound(ReliableHoldWindow &w, HeldSoundKind kind, bool bReliable,
	bool bWaited, unsigned int waitedMS);

// [Kaori-Chani] After a drain at nowMS: a hold starts while a received packet waits, ends once
// none does, and the window starts at the first drain.
void ComputeNoteWaiting(ReliableHoldWindow &w, unsigned int nowMS, bool bWaiting);

// [Kaori-Chani] One kind's figures: parsed, held, and the held time's p50, p95 and longest.
struct HeldSoundFigures
{
	unsigned int parsed = 0;
	unsigned int held = 0;
	unsigned int p50 = 0;
	unsigned int p95 = 0;
	unsigned int max = 0;
};

// [Kaori-Chani] A window's figures: its length, the packets parsed and held, their wait, the time
// a hold ran (a share of the window in percent), and each kind of sound command's.
struct ReliableHoldReport
{
	unsigned int windowMS = 0;
	unsigned int packets = 0;
	unsigned int holds = 0;
	unsigned int heldMS = 0;
	unsigned int longestMS = 0;
	unsigned int holdingMS = 0;
	double holdingShare = 0.0;
	HeldSoundFigures sounds[kHeldSoundKinds];
};

// [Kaori-Chani] The window's figures at nowMS, a running hold counted to then; a reset starts the
// next window there, a running hold carried into it.
void ComputeHoldReport(ReliableHoldWindow &w, unsigned int nowMS, bool bReset,
	ReliableHoldReport &out);

// [Kaori-Chani] The nearest-rank percentile of values, which it sorts; 0 for none.
unsigned int ComputeNearestRank(std::vector<unsigned int> &values, unsigned int percent);

}} // namespace zx::netclient

#endif // ZX_RELIABLEHOLD_COMPUTE_H
