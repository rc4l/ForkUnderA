// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

#include "earlycall_compute.h"

namespace zx { namespace netsnapshot {

SnapEarlyCallQueue ComputeEarlyCallQueue(bool unresolved, unsigned int queued)
{
	if (unresolved == false)
		return kSnapEarlyRunNow;
	return (queued < kSnapEarlyCallMax) ? kSnapEarlyWait : kSnapEarlyRefused;
}

bool ComputeEarlyCallSuperseded(unsigned int waitingKey, unsigned int newKey)
{
	return (newKey != 0) && (waitingKey == newKey);
}

SnapEarlyCallFate ComputeEarlyCallFate(bool found, bool left, bool streaming, bool joining,
	unsigned int tics, unsigned int frames)
{
	if (found)
		return kSnapEarlyFound;
	if (left)
		return kSnapEarlyLeft;
	if (streaming == false)
		return (joining && (tics < kSnapEarlyJoinTics)) ? kSnapEarlyKeep : kSnapEarlyExpired;
	if ((tics >= kSnapEarlyCallTics) && (frames >= kSnapEarlyCallFrames))
		return kSnapEarlyExpired;
	return kSnapEarlyKeep;
}

}} // namespace zx::netsnapshot
