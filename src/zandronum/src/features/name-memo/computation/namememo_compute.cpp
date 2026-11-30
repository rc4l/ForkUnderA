// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/name-memo/computation/namememo_compute.h"

#include <cstdint>
#include <vector>

namespace
{

// [Doruk-Aksoy] Set when the thread's memos were freed, and trivially destroyed itself, so it still reads true for the rest of the thread.
thread_local bool t_memosFreed = false;

// [Doruk-Aksoy] The holders of the thread's memos, freed and emptied when the thread ends.
struct MemoRelease
{
	std::vector<ZxNameMemo **> holders;
	~MemoRelease() { ComputeNameMemoReleaseThread(); }
};

thread_local MemoRelease t_memoRelease;

} // namespace

void ComputeNameMemoReleaseThread()
{
	t_memosFreed = true;
	for (ZxNameMemo **holder : t_memoRelease.holders)
	{
		delete *holder;
		*holder = nullptr;
	}
	t_memoRelease.holders.clear();
}

ZxNameMemo &ComputeNameMemoFor(ZxNameMemo *&holder)
{
	if (holder == nullptr)
	{
		holder = new ZxNameMemo();
		// [Doruk-Aksoy] Once the thread's memos were freed its release list is gone too, so a later one stays.
		if (!t_memosFreed) t_memoRelease.holders.push_back(&holder);
	}
	return *holder;
}

int ComputeNameMemoSlot(const void *key)
{
	const uintptr_t k = reinterpret_cast<uintptr_t>(key);
	return int(((k >> 3) ^ (k >> 11)) & (kZxNameMemoSlots - 1));
}

void *ComputeNameMemoFind(const ZxNameMemo &memo, const void *key, unsigned generation)
{
	if (memo.generation != generation) return nullptr;
	const int slot = ComputeNameMemoSlot(key);
	return memo.key[slot] == key ? memo.value[slot] : nullptr;
}

void ComputeNameMemoStore(ZxNameMemo &memo, const void *key, void *value, unsigned generation)
{
	if (memo.generation != generation)
	{
		for (int i = 0; i < kZxNameMemoSlots; i++)
		{
			memo.key[i] = nullptr;
			memo.value[i] = nullptr;
		}
		memo.generation = generation;
	}
	const int slot = ComputeNameMemoSlot(key);
	memo.key[slot] = key;
	memo.value[slot] = value;
}
