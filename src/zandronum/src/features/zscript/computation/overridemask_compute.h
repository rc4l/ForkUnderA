// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Which engine virtuals or handler events a script class overrides, read from its virtual table.
#pragma once

#include <cstddef>
#include <cstdint>

namespace zs {

// [rc4l] One engine virtual: its slot in a virtual table, the function the engine's class has there, and its bit.
struct OverrideSlot
{
	unsigned Index;
	const void *Base;
	uint64_t Bit;
};

// [rc4l] The bits of the slots whose function in the table is not the base's; a slot never found or past the table is no override.
inline uint64_t ComputeOverrideMask(const void *const *table, unsigned size, const OverrideSlot *slots, int count)
{
	uint64_t mask = 0;
	for (int i = 0; i < count; i++)
	{
		const OverrideSlot &slot = slots[i];
		if (slot.Base != nullptr && slot.Index < size && table[slot.Index] != slot.Base) mask |= slot.Bit;
	}
	return mask;
}

// [rc4l] Whether an object's play overrides run on this machine: where play code runs, and anywhere for a client-side object, which lives where it was made.
inline bool ComputeOverrideRunsHere(bool playCodeRunsHere, bool clientSide)
{
	return playCodeRunsHere || clientSide;
}

// [rc4l] Whether each entry's Bit is the bit of its place, as a table whose slots are found by bit must be.
template <class Entry, size_t N>
constexpr bool ComputeInBitOrder(const Entry (&entries)[N])
{
	for (size_t i = 0; i < N; i++) if (uint64_t(entries[i].Bit) != uint64_t(1) << i) return false;
	return true;
}

// [rc4l] The place of a single bit among the slots, counted from the lowest.
inline int ComputeOverrideSlot(uint64_t bit)
{
	int index = 0;
	while (bit > 1)
	{
		bit >>= 1;
		index++;
	}
	return index;
}

} // namespace zs
