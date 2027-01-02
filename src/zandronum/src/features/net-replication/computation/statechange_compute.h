// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

// [MGOOOOOO] What of an actor its own state's action changed that a server tells clients whose copies run no states.
#ifndef ZX_STATECHANGE_COMPUTE_H
#define ZX_STATECHANGE_COMPUTE_H

#include <cstdint>
#include <vector>

namespace zx { namespace netreplication {

// [MGOOOOOO] An action's changes as bits: one for each flag word in ReadFlagWords' order, then the two sizes.
enum : uint32_t { kChangedRadius = 1u << 30, kChangedHeight = 1u << 31 };

// [MGOOOOOO] actor.h's bits the rule names, asserted against it in statechange.cpp.
enum : uint32_t
{
	kToldMF_SOLID = 0x00000002, kToldMF_SHOOTABLE = 0x00000004, kToldMF_AMBUSH = 0x00000020, kToldMF_FLOAT = 0x00004000, kToldMF_SKULLFLY = 0x01000000,
	kToldMF3_NOSIGHTCHECK = 0x00000080, kToldMF5_CHASEGOAL = 0x00000080,
};

// [MGOOOOOO] The changed bits of a flag word worth telling: not the engine's or a chasing monster's own marks, nor those a death clears, which a client's copy drops as it dies.
uint32_t ComputeStateChangeTold(int word, uint32_t before, uint32_t after, bool corpse);

// [MGOOOOOO] One actor's untold changes this tic, by net id.
struct StateChange
{
	int netId;
	uint32_t changed;
};

// [MGOOOOOO] Adds an action's changes to the tic's list, to the last row when it is the same actor's, as in a chain of states without a tic; nothing for no change or no id.
void ComputeAddStateChange(std::vector<StateChange> &list, int netId, uint32_t changed);

}} // namespace zx::netreplication

#endif // ZX_STATECHANGE_COMPUTE_H
