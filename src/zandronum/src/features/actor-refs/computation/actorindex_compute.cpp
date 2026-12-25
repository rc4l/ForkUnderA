// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/actor-refs/computation/actorindex_compute.h"

namespace zx { namespace actorrefs {

IndexSetResult ComputeIndexSet(bool haveActor, int n, bool isClient, bool serverActor)
{
	if (!haveActor)
		return kIndexNoActor;
	if (!ComputeIndexValid(n))
		return kIndexOutOfRange;
	return (isClient && serverActor) ? kIndexClientRefused : kIndexSet;
}

bool ComputeIndexOnMirror(bool carriedLevel, bool haveMirror, bool haveLegacy)
{
	return haveMirror && (carriedLevel || (haveLegacy == false));
}

bool ComputeIndexInRange(int index, int lo, int hi)
{
	return index != 0 && index >= lo && index <= (hi == 0 ? lo : hi);
}

const void *IndexTable::Set(const void *holder, int current, int n)
{
	Release(holder, current);
	if (n <= 0 || !ComputeIndexValid(n))
		return nullptr;
	if (static_cast<size_t>(n) >= holders_.size())
		holders_.resize(static_cast<size_t>(n) + 1, nullptr);
	const void *displaced = holders_[n];
	holders_[n] = holder;
	return displaced != holder ? displaced : nullptr;
}

const void *IndexTable::Holder(int n) const
{
	return (n > 0 && static_cast<size_t>(n) < holders_.size()) ? holders_[n] : nullptr;
}

void IndexTable::Release(const void *holder, int n)
{
	if (n > 0 && static_cast<size_t>(n) < holders_.size() && holders_[n] == holder)
		holders_[n] = nullptr;
}

}} // namespace zx::actorrefs
