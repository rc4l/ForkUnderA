// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] A player's held amounts as clients were last told, and what to tell them when the server's differ.

#ifndef ZX_HELDSTATE_COMPUTE_H
#define ZX_HELDSTATE_COMPUTE_H

#include <vector>

namespace zx { namespace netreplication {

// [rc4l] One item type a player holds, by its class, and its amount.
struct HeldAmount
{
	const void *type;
	int amount;
};

typedef std::vector<HeldAmount> HeldList;

// [rc4l] The amounts to tell clients: each told type whose amount now differs, and one now gone at 0; a type clients were never told of is left to the give that brought it.
HeldList ComputeHeldSends(const HeldList &told, const HeldList &now);

// [rc4l] What clients hold after a run each makes too, the player's own weapon states: a told type moves by the run's change, one the run took is gone, and one it gave is held.
void ComputeAbsorbRun(HeldList &told, const HeldList &before, const HeldList &after);

// [rc4l] A command told clients a type's amount, which the compare holds them to from now, a type new to it included.
void ComputeNoteHeld(HeldList &told, const void *type, int amount);

}} // namespace zx::netreplication

#endif // ZX_HELDSTATE_COMPUTE_H
