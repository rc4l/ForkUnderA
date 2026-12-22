// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_NETREFS_COMPUTE_H
#define ZX_NETREFS_COMPUTE_H

#include <cstdint>

#include "features/net-snapshot/computation/generation_compute.h"

namespace zx { namespace actorrefs {

// [Doruk-Aksoy] A net ref is the actor's net id in bits 0-15, its id's generation in 16-23 and this mark in bit 24, so generation 0 is still checked.
constexpr int32_t kNetRefMark = 1 << 24;

// [Doruk-Aksoy] The ACS function numbers, after the index's 24154-24156.
enum NetRefFunction
{
	kNamedExecuteRefs = 24157,
	kRefNetID = 24158,
	kNetIDRef = 24159,
};

// [Doruk-Aksoy] The client tics an actor counts as new, whose enter a client may not have acked yet: the bound a waiting call keeps to.
constexpr int kNetRefFreshTics = 35;

// [Doruk-Aksoy] The net ref of id `netID` holding generation `generation`, 0 for no id or one past 16 bits.
int32_t ComputeNetRefValue(unsigned int netID, unsigned int generation);

// [Doruk-Aksoy] The net id a value names: a marked net ref's, or a bare net id from GetNetID, else 0.
unsigned int ComputeNetRefID(int32_t value);

// [Doruk-Aksoy] Whether a value carries a generation to check, which a bare net id does not.
inline bool ComputeNetRefMarked(int32_t value)
{
	return ComputeNetRefID(value) != 0 && (value & kNetRefMark) != 0;
}

// [Doruk-Aksoy] The generation a marked value carries.
inline unsigned int ComputeNetRefGen(int32_t value)
{
	return (static_cast<uint32_t>(value) >> 16) & 0xFFu;
}

// [Doruk-Aksoy] Whether argument `i` of fua_NamedExecuteRefs is a ref by `mask`, bit 0 the first of four.
inline bool ComputeRefArgBit(int mask, int i)
{
	return i >= 0 && i < 4 && ((mask >> i) & 1) != 0;
}

// [Doruk-Aksoy] What one client is sent for a ref: the value, unless the snapshot decides who holds the actor and this client neither holds it nor may get its enter yet.
inline int32_t ComputeNetRefSent(int32_t value, bool perClient, bool believes, bool fresh)
{
	return (perClient == false || believes || fresh) ? value : 0;
}

// [Doruk-Aksoy] The most distinct argument sets one call sends, two choices for each of four refs, so each set's command is built once.
constexpr int kNetRefGroups = 16;

// [Doruk-Aksoy] The index in `groups` of the set equal to `sent`, added at `count` when none is, -1 when `capacity` sets are already held.
int ComputeSentGroup(int32_t (*groups)[4], int &count, int capacity, const int32_t *sent);

// [Doruk-Aksoy] Where an arriving value stands on a client.
enum NetRefFate
{
	kNetRefNone,
	kNetRefActor,
	kNetRefWaits,
};

// [Doruk-Aksoy] Its fate from whether an actor holds the id, how the value's generation stands to the holder's, and whether a mirror may still enter for it.
NetRefFate ComputeNetRefFate(bool haveActor, netsnapshot::ESnapGeneration generation, bool mayEnter);

}} // namespace zx::actorrefs

#endif
