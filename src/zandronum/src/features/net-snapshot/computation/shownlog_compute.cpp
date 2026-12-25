// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: shownlog_compute.cpp
//
// Description: The frames that drew one player. See shownlog_compute.h.
//
//-----------------------------------------------------------------------------

#include "features/net-snapshot/computation/shownlog_compute.h"

namespace zx { namespace netsnapshot {

static unsigned int shown_Slot(int tic)
{
	return (unsigned int)tic % (unsigned int)SNAP_SHOWN_TOLDS;
}

void ComputeShownTold(SnapShownTolds& t, const SnapShownTold& told)
{
	t.at[shown_Slot(told.tic)] = told;
}

void ComputeShownFill(const SnapShownTolds& t, int playedTic, SnapShownFrame& frame)
{
	const SnapShownTold& told = t.at[shown_Slot(playedTic)];
	const bool bKept = (told.tic == playedTic) && (told.waits >= 0);
	frame.waits = bKept ? told.waits : -1;
	for (int a = 0; a < 3; ++a)
		frame.newest[a] = bKept ? told.at[a] : fixed_t(0);
}

void ComputeShownNote(SnapShownLog& log, int player, const SnapShownFrame& frame)
{
	if (player != log.player)
		return;
	if (log.frames.size() < SNAP_SHOWN_FRAMES)
		log.frames.push_back(frame);
	else
		++log.lost;
}

unsigned int ComputeShownTake(SnapShownLog& log, int player, std::vector<SnapShownFrame>& out)
{
	out.clear();
	unsigned int lost = 0;
	if (player == log.player)
	{
		out.swap(log.frames);
		lost = log.lost;
	}
	log.frames.clear();
	log.lost = 0;
	log.player = player;
	return lost;
}

} } // namespace zx::netsnapshot
