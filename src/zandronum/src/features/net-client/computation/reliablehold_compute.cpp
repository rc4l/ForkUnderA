// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

#include "features/net-client/computation/reliablehold_compute.h"

#include <algorithm>

namespace zx { namespace netclient {

HeldSoundKind ComputeStartSoundKind(int channel, int loopFlag)
{
	return (channel & loopFlag) ? kHeldLoopStart : kHeldOneShot;
}

bool ComputeReliableWaits(long sequence, long lastParsed)
{
	return sequence > lastParsed + 1;
}

unsigned int ComputeWaitedMS(bool bWaited, unsigned int arrivalMS, unsigned int nowMS)
{
	return bWaited ? (nowMS - arrivalMS) : 0;
}

void ComputeNotePacketParsed(ReliableHoldWindow &w, bool bWaited, unsigned int waitedMS)
{
	++w.packets;
	if (bWaited == false)
		return;
	++w.holds;
	w.heldMS += waitedMS;
	w.longestMS = std::max(w.longestMS, waitedMS);
}

void ComputeNoteHeldSound(ReliableHoldWindow &w, HeldSoundKind kind, bool bReliable,
	bool bWaited, unsigned int waitedMS)
{
	if (bReliable == false)
		return;
	++w.sounds[kind];
	if (bWaited)
		w.soundHeldMS[kind].push_back(waitedMS);
}

void ComputeNoteWaiting(ReliableHoldWindow &w, unsigned int nowMS, bool bWaiting)
{
	if (w.bStarted == false)
	{
		w.bStarted = true;
		w.startMS = nowMS;
	}
	if (bWaiting && (w.bHolding == false))
	{
		w.bHolding = true;
		w.holdingSinceMS = nowMS;
	}
	else if ((bWaiting == false) && w.bHolding)
	{
		w.bHolding = false;
		w.holdingMS += nowMS - w.holdingSinceMS;
	}
}

unsigned int ComputeNearestRank(std::vector<unsigned int> &values, unsigned int percent)
{
	if (values.empty())
		return 0;
	std::sort(values.begin(), values.end());
	const size_t n = values.size();
	const size_t rank = (n * percent + 99) / 100;
	return values[(rank > 0) ? (rank - 1) : 0];
}

void ComputeHoldReport(ReliableHoldWindow &w, unsigned int nowMS, bool bReset,
	ReliableHoldReport &out)
{
	const unsigned int running = w.bHolding ? (nowMS - w.holdingSinceMS) : 0;
	out.windowMS = w.bStarted ? (nowMS - w.startMS) : 0;
	out.packets = w.packets;
	out.holds = w.holds;
	out.heldMS = w.heldMS;
	out.longestMS = w.longestMS;
	out.holdingMS = w.holdingMS + running;
	out.holdingShare = (out.windowMS > 0) ? (100.0 * out.holdingMS / out.windowMS) : 0.0;
	for (int k = 0; k < kHeldSoundKinds; ++k)
	{
		HeldSoundFigures &f = out.sounds[k];
		std::vector<unsigned int> &held = w.soundHeldMS[k];
		f.parsed = w.sounds[k];
		f.held = (unsigned int)held.size();
		f.p50 = ComputeNearestRank(held, 50);
		f.p95 = ComputeNearestRank(held, 95);
		f.max = held.empty() ? 0 : held.back();
	}
	if (bReset == false)
		return;
	const bool bHolding = w.bHolding;
	w = ReliableHoldWindow();
	w.bStarted = true;
	w.startMS = nowMS;
	w.bHolding = bHolding;
	w.holdingSinceMS = nowMS;
}

}} // namespace zx::netclient
