// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Records for the few monsters of A_fua_Chase that need one, kept off the actor, which holds only its place among them in its Course, plus one.
#ifndef ZX_FINECHASE_POOL_H
#define ZX_FINECHASE_POOL_H

#include <cstddef>
#include <cstdint>
#include <deque>
#include <vector>

#include "actor.h"

namespace zx { namespace finechase {

// [Doruk-Aksoy] T has the owner it is of, NULL while it is free, and never moves.
template <class T, uint16_t Course::*Place> class Pool
{
public:
	T *Of(const AActor *actor)
	{
		const size_t place = actor->FuaCourse.*Place;
		return place > 0 && place <= items.size() && items[place - 1].owner == actor ? &items[place - 1] : NULL;
	}
	// [Doruk-Aksoy] Its record, a new one if it has none, or NULL with no room for more.
	T *For(AActor *actor)
	{
		if (T *known = Of(actor))
			return known;
		size_t place;
		if (!freed.empty())
		{
			place = freed.back();
			freed.pop_back();
			items[place - 1] = T();
		}
		else if (items.size() < UINT16_MAX)
		{
			items.push_back(T());
			place = items.size();
		}
		else
			return NULL;
		items[place - 1].owner = actor;
		actor->FuaCourse.*Place = (uint16_t)place;
		return &items[place - 1];
	}
	void Forget(AActor *actor)
	{
		if (T *known = Of(actor))
		{
			known->owner = NULL;
			freed.push_back(actor->FuaCourse.*Place);
		}
		actor->FuaCourse.*Place = 0;
	}
	void Clear()
	{
		items.clear();
		freed.clear();
	}
	std::deque<T> items;
private:
	std::vector<uint16_t> freed;
};

// [Doruk-Aksoy] A monster's own share of the range a class gives a property, whose two ends are these.
int OwnShare(const AActor *actor, unsigned least, unsigned most);
// [Doruk-Aksoy] A number of the monster's own that stays the same all its life.
uint32_t SeedOf(const AActor *actor);

}} // namespace zx::finechase

#endif // ZX_FINECHASE_POOL_H
