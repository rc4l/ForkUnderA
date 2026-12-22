// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

#include "uvreapply_compute.h"

namespace zx { namespace netsnapshot {

void ComputeUvLogClear(SnapUvLog& log)
{
	log.first = 0;
	log.count = 0;
	log.bLost = false;
	log.lostTic = 0;
}

unsigned int ComputeUvLogAdd(SnapUvLog& log, int tic)
{
	if (log.count == SNAP_UV_LOG_MAX)
	{
		const int dropped = log.tic[log.first];
		if ((log.bLost == false) || (dropped > log.lostTic))
			log.lostTic = dropped;
		log.bLost = true;
		log.first = (log.first + 1) % SNAP_UV_LOG_MAX;
		--log.count;
	}
	const unsigned int slot = (log.first + log.count) % SNAP_UV_LOG_MAX;
	log.tic[slot] = tic;
	++log.count;
	return slot;
}

void ComputeUvReplay(SnapUvLog& log, int toldTic, SnapUvReplay& out)
{
	while ((log.count > 0) && (log.tic[log.first] <= toldTic))
	{
		log.first = (log.first + 1) % SNAP_UV_LOG_MAX;
		--log.count;
	}
	out.count = 0;
	// [Kaori-Chani] A run a resync put out of order stays in place, run again only past toldTic.
	for (unsigned int i = 0; i < log.count; ++i)
	{
		const unsigned int slot = (log.first + i) % SNAP_UV_LOG_MAX;
		if (log.tic[slot] > toldTic)
			out.slot[out.count++] = slot;
	}
	out.bShort = log.bLost && (log.lostTic > toldTic);
	if (log.bLost && (log.lostTic <= toldTic))
		log.bLost = false;
}

bool ComputeUvHolds(int toldTic, int mirrorTic)
{
	return toldTic > mirrorTic;
}

bool ComputeUvRuns(bool bTold, int toldTic, int runTic)
{
	return (bTold == false) || (runTic > toldTic);
}

}} // namespace zx::netsnapshot
