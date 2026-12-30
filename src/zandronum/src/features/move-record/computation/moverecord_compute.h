// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] A monster's move log: what its own states changed since its melee or missile move began, to put back if the move is interrupted.

#ifndef ZX_MOVERECORD_COMPUTE_H
#define ZX_MOVERECORD_COMPUTE_H

#include <cstddef>
#include <cstdint>

#include "features/net-snapshot/computation/flags_compute.h"	// SNAPFW_*, the flag words' order

namespace zx { namespace moverecord {

enum MoveKind { kMoveNone = 0, kMoveMelee = 1, kMoveMissile = 2 };

// [Doruk-Aksoy] The ACS function numbers, which compiled scripts hold.
enum { kGetActorMove = 24142, kGetActorMoveTic = 24143, kInterruptActorMove = 24144 };

// [Doruk-Aksoy] The fields a log can hold: the flag words in the snapshot's order, then three whole values.
enum { kFieldAlpha = netsnapshot::SNAPFW_COUNT, kFieldRenderStyle, kFieldGravity, kFieldCount };

// [Doruk-Aksoy] actor.h's chase bookkeeping bits, which A_Chase and P_Move change inside any move and a log never holds.
enum : uint32_t
{
	kMF_JUSTHIT = 0x00000040, kMF_JUSTATTACKED = 0x00000080, kMF_INCHASE = 0x00002000, kMF_INFLOAT = 0x00200000,
	kMF4_INCOMBAT = 0x00008000,
	kFUAF_HELD = 0x08000000,	// [Doruk-Aksoy] features/actor-hold's, which an interrupt leaves alone
};

// [Doruk-Aksoy] One changed field: the bits the move changed, their value before it, and the value it left them at.
struct MoveLogEntry
{
	int field;
	uint64_t mask;
	uint64_t original;
	uint64_t left;
};

struct MoveLog
{
	int count;
	MoveLogEntry entries[kFieldCount];
};

// [Doruk-Aksoy] Whether a field changes as one value (alpha, render style, gravity) rather than bit by bit.
bool ComputeFieldIsWhole(int field);

// [Doruk-Aksoy] The flag send's FlagSet numbers (network.h), which go out as a byte and only ever grow at the end; moverecord.cpp pins each to the engine's.
enum : int { kSetUnknown, kSetFlags, kSetFlags2, kSetFlags3, kSetFlags4, kSetFlags5, kSetFlags6, kSetFlags7, kSetFlagsST, kSetFlags8, kSetFlags9,
	kSetMvFlags, kSetFuaFlags, kSetRenderFlags, kSetBounceFlags, kSetRenderFlags2, kSetCount };

// [Doruk-Aksoy] The FlagSet a restore writes one of ReadFlagWords' words back through (actorflags::SetFlagWord), kSetUnknown for a field that is no flag word.
int ComputeFlagWordSet(int field);

// [Doruk-Aksoy] The bits of a field a log may hold: a flag word's without the engine's bookkeeping bits, all of a whole value's.
uint64_t ComputeFieldLoggable(int field);

// [Doruk-Aksoy] Folds one change the move's own states made to a field into the log; true if the log changed.
bool ComputeNoteChange(MoveLog &log, int field, uint64_t before, uint64_t after);

// [Doruk-Aksoy] A field's value once its entry is put back: only bits still at what the move left go back to their original.
uint64_t ComputeRestoredValue(const MoveLogEntry &entry, uint64_t live);

// [Doruk-Aksoy] Whether a state at offset from a sequence's first state is inside a sequence of length states.
bool ComputeInSpan(ptrdiff_t offset, int length);

// [Doruk-Aksoy] How many states a sequence runs from first, each next state the one after it, at most cap; 0 for none.
template <class State, class NextFn>
int ComputeRunLength(const State *first, NextFn next, int cap)
{
	if (first == NULL || cap <= 0)
		return 0;
	int n = 1;
	for (const State *s = first; n < cap && next(s) == s + 1; ++s)
		++n;
	return n;
}

}} // namespace zx::moverecord

#endif // ZX_MOVERECORD_COMPUTE_H
