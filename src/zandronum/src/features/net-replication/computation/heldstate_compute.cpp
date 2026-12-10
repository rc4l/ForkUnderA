// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/net-replication/computation/heldstate_compute.h"

namespace zx { namespace netreplication {

namespace {

// [rc4l] The first entry of a type, as FindInventory finds the first item of a class, or null.
const HeldAmount *Find(const HeldList &list, const void *type)
{
	for (const HeldAmount &h : list)
		if (h.type == type) return &h;
	return nullptr;
}

HeldAmount *Find(HeldList &list, const void *type)
{
	for (HeldAmount &h : list)
		if (h.type == type) return &h;
	return nullptr;
}

void Remove(HeldList &list, const void *type)
{
	for (size_t i = 0; i < list.size(); i++)
		if (list[i].type == type) { list.erase(list.begin() + i); return; }
}

} // namespace

HeldList ComputeHeldSends(const HeldList &told, const HeldList &now)
{
	HeldList sends;
	for (const HeldAmount &t : told)
	{
		const HeldAmount *n = Find(now, t.type);
		const int amount = n != nullptr ? n->amount : 0;
		if (amount != t.amount) sends.push_back({ t.type, amount });
	}
	return sends;
}

void ComputeAbsorbRun(HeldList &told, const HeldList &before, const HeldList &after)
{
	for (const HeldAmount &b : before)
	{
		const HeldAmount *a = Find(after, b.type);
		HeldAmount *t = Find(told, b.type);
		if (a == nullptr) Remove(told, b.type);
		else if (t != nullptr) t->amount += a->amount - b.amount;
	}
	for (const HeldAmount &a : after)
	{
		if (Find(before, a.type) != nullptr) continue;
		HeldAmount *t = Find(told, a.type);
		if (t != nullptr) t->amount = a.amount;
		else told.push_back(a);
	}
}

void ComputeNoteHeld(HeldList &told, const void *type, int amount)
{
	HeldAmount *t = Find(told, type);
	if (t != nullptr) t->amount = amount;
	else told.push_back({ type, amount });
}

}} // namespace zx::netreplication
