// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The places in the scene buffer that pieces left, for the next pieces that suit them.

#ifndef ZX_SPARESLOTS_COMPUTE_H
#define ZX_SPARESLOTS_COMPUTE_H

#include <cstddef>
#include <unordered_map>
#include <vector>

namespace zx { namespace hwrender {

// [Doruk-Aksoy] What a piece must share with a place's batch, and the vertices the place holds.
struct SpareSlotKey
{
	const void *material;
	const void *baseTex;
	int blend;
	unsigned capacity;
	bool operator==(const SpareSlotKey &k) const { return material == k.material && baseTex == k.baseTex && blend == k.blend && capacity == k.capacity; }
};

struct SpareSlotHash
{
	size_t operator()(const SpareSlotKey &k) const;
};

class SpareSlots
{
public:
	void Clear() { m_slots.clear(); }
	void Give(const SpareSlotKey &key, unsigned slot) { m_slots[key].push_back(slot); }
	// [Doruk-Aksoy] The last place given for key that still stands empty by empty(slot), or -1; one a returning piece took back is forgotten.
	template <class Empty>
	int Take(const SpareSlotKey &key, const Empty &empty)
	{
		const auto found = m_slots.find(key);
		while (found != m_slots.end() && !found->second.empty())
		{
			const unsigned slot = found->second.back();
			found->second.pop_back();
			if (empty(slot)) return (int)slot;
		}
		return -1;
	}

private:
	std::unordered_map<SpareSlotKey, std::vector<unsigned>, SpareSlotHash> m_slots;
};

}} // namespace zx::hwrender

#endif
