// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_ACTORINDEX_COMPUTE_H
#define ZX_ACTORINDEX_COMPUTE_H

#include <cstddef>
#include <vector>

namespace zx { namespace actorrefs {

// [Doruk-Aksoy] Actor indices run from 1 to kIndexLimit - 1, the 20 bits the snapshot's index group carries; 0 is none.
constexpr int kIndexLimit = 1 << 20;

// [Doruk-Aksoy] Whether fua_SetActorIndex takes `n`: 0 clears, a negative one or one past the limit is refused.
inline bool ComputeIndexValid(int n)
{
	return n >= 0 && n < kIndexLimit;
}

// [Doruk-Aksoy] What one fua_SetActorIndex call does.
enum IndexSetResult
{
	kIndexSet,
	kIndexNoActor,
	kIndexOutOfRange,
	kIndexClientRefused,
};

// [Doruk-Aksoy] A call's outcome: a client may index its own client-side actors, never one the server sends it.
IndexSetResult ComputeIndexSet(bool haveActor, int n, bool isClient, bool serverActor);

// [Doruk-Aksoy] Whether a client's mirror holds the server's index rather than the actor behind it: at level 3, where scripts find mirrors, and below it when no actor stands behind the mirror.
bool ComputeIndexOnMirror(bool carriedLevel, bool haveMirror, bool haveLegacy);

// [Doruk-Aksoy] Whether FQ_INDEX lo, hi keeps an actor holding `index`: one with none never matches, and hi 0 means lo alone.
bool ComputeIndexInRange(int index, int lo, int hi);

// [Doruk-Aksoy] Each index's one holder on this machine, grown on demand; holders are opaque, so the table is tested without actors.
class IndexTable
{
public:
	// [Doruk-Aksoy] Gives `n` to `holder`, which holds `current`: frees `current`, and returns the other holder `n` is taken from, or null.
	const void *Set(const void *holder, int current, int n);

	// [Doruk-Aksoy] The holder of `n`, null for none or outside the table.
	const void *Holder(int n) const;

	// [Doruk-Aksoy] Frees `n` when `holder` holds it, as its actor goes.
	void Release(const void *holder, int n);

	// [Doruk-Aksoy] Empties the table for a new level, whose actors give their indices back as they load.
	void Reset() { holders_.clear(); }

	size_t Size() const { return holders_.size(); }

private:
	std::vector<const void *> holders_;
};

}} // namespace zx::actorrefs

#endif
