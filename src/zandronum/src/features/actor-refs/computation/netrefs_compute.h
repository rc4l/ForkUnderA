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

// [Doruk-Aksoy] Whether each client's copy of a ref waits on whether it holds the actor: the snapshot decides who does, and the actor is past its enter grace.
inline bool ComputeNetRefNeedsCheck(bool perClient, bool fresh)
{
	return perClient && !fresh;
}

// [Doruk-Aksoy] What one client is sent for a ref: the value, unless it needs the check and this client neither holds the actor nor has its enter in flight.
inline int32_t ComputeNetRefSent(int32_t value, bool needsCheck, bool mayHold)
{
	return (needsCheck == false || mayHold) ? value : 0;
}

// [Doruk-Aksoy] A ref argument travels as its net id and its generation in two variable-length fields, so a low id costs a byte, not a long; any other argument as it is, generation 0.
inline int ComputeSentArgField(bool ref, int32_t sent)
{
	return ref ? static_cast<int>(ComputeNetRefID(sent)) : sent;
}

inline int ComputeSentGenField(bool ref, int32_t sent)
{
	return ref && ComputeNetRefMarked(sent) ? static_cast<int>(ComputeNetRefGen(sent)) : 0;
}

// [Doruk-Aksoy] The net ref a client rebuilds from those two fields, 0 for either out of range.
inline int32_t ComputeNetRefFromWire(int id, int gen)
{
	return (id <= 0 || gen < 0 || gen > 0xFF) ? 0 : ComputeNetRefValue(static_cast<unsigned int>(id), static_cast<unsigned int>(gen));
}

// [Doruk-Aksoy] The mask the four ref bits of a FuaACSScriptExecuteRefs make, bit 0 the first argument.
inline int ComputeRefMaskOf(bool ref0, bool ref1, bool ref2, bool ref3)
{
	return (ref0 ? 1 : 0) | (ref1 ? 2 : 0) | (ref2 ? 4 : 0) | (ref3 ? 8 : 0);
}

// [Doruk-Aksoy] The values a client takes from the four argument fields: a ref argument's net ref rebuilt from its id and generation, any other as sent.
inline void ComputeNetRefsFromWire(const int *fields, const int *gens, int mask, int32_t *sent)
{
	for (int i = 0; i < 4; ++i)
		sent[i] = ComputeRefArgBit(mask, i) ? ComputeNetRefFromWire(fields[i], gens[i]) : fields[i];
}

// [Doruk-Aksoy] A line travels as its number plus one, so the common no line (below 0) costs two bits.
inline int ComputeLineToWire(int lineid)
{
	return lineid < 0 ? 0 : lineid + 1;
}

inline int ComputeLineFromWire(int sent)
{
	return sent <= 0 ? -1 : sent - 1;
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
