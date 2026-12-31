// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

#include "features/net-replication/computation/statechange_compute.h"

#include "features/move-record/computation/moverecord_compute.h"

namespace zx { namespace netreplication {

namespace {

// [MGOOOOOO] actor.h's bits, restated as this includes no engine header and asserted against it in statechange.cpp.
const uint32_t kDeathClears = kToldMF_SOLID | kToldMF_SHOOTABLE | kToldMF_FLOAT | kToldMF_SKULLFLY;

// [MGOOOOOO] A monster's marks besides those a move's log leaves out: deaf, on its way to a goal, and blind for now.
uint32_t MonsterMarks(int word)
{
	if (word == netsnapshot::SNAPFW_FLAGS)
		return kToldMF_AMBUSH;
	if (word == netsnapshot::SNAPFW_FLAGS3)
		return kToldMF3_NOSIGHTCHECK;
	return word == netsnapshot::SNAPFW_FLAGS5 ? uint32_t(kToldMF5_CHASEGOAL) : 0;
}

} // namespace

uint32_t ComputeStateChangeTold(int word, uint32_t before, uint32_t after, bool corpse)
{
	uint32_t told = (before ^ after) & uint32_t(moverecord::ComputeFieldLoggable(word)) & ~MonsterMarks(word);
	if (corpse && word == netsnapshot::SNAPFW_FLAGS)
		told &= ~(before & ~after & kDeathClears);
	return told;
}

void ComputeAddStateChange(std::vector<StateChange> &list, int netId, uint32_t changed)
{
	if (netId == 0 || changed == 0)
		return;
	if (!list.empty() && list.back().netId == netId)
		list.back().changed |= changed;
	else
		list.push_back({ netId, changed });
}

}} // namespace zx::netreplication
