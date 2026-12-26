// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_ACSHANDLES_COMPUTE_H
#define ZX_ACSHANDLES_COMPUTE_H

#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>
#include <vector>

#include "features/actor-sync/computation/actorsync_compute.h"

namespace zx { namespace acshandles {

// [Doruk-Aksoy] A handle is bit 31 clear, bit 30 set, a generation in bits 29-19 and a slot in bits 18-0.
constexpr int kSlotBits = 19;
constexpr int kGenerationBits = 11;
constexpr uint32_t kMaxSlot = (uint32_t(1) << kSlotBits) - 1;
constexpr uint32_t kMaxGeneration = (uint32_t(1) << kGenerationBits) - 1;
constexpr uint32_t kRefMarker = uint32_t(1) << 30;

// [Doruk-Aksoy] Every reference is at or below this, so the negative TIDs above it stay ordinary TIDs (FUA_REF_MAX to scripts).
constexpr int32_t kRefMax = -static_cast<int32_t>(kRefMarker);

// [Doruk-Aksoy] The encoding helpers, HandleOf and Resolve are inline, as every reference lookup and ActivatorRef runs them.

// [Doruk-Aksoy] The handle for `slot` at `generation`, or 0 when the slot is 0 or either is out of range.
inline int32_t ComputeHandle(uint32_t slot, uint32_t generation)
{
	if (slot == 0 || slot > kMaxSlot || generation > kMaxGeneration)
		return 0;
	return static_cast<int32_t>(kRefMarker | (generation << kSlotBits) | slot);
}

// [Doruk-Aksoy] The slot and generation a handle names; a negative handle names slot 0.
inline uint32_t ComputeHandleSlot(int32_t handle)
{
	return handle > 0 ? static_cast<uint32_t>(handle) & kMaxSlot : 0;
}

inline uint32_t ComputeHandleGeneration(int32_t handle)
{
	return handle > 0 ? (static_cast<uint32_t>(handle) >> kSlotBits) & kMaxGeneration : 0;
}

// [Doruk-Aksoy] Scripts see a handle negated (an actor reference, usable wherever a TID goes); 0 stays 0.
inline int32_t ComputeRefOf(int32_t handle)
{
	return handle > 0 ? -handle : 0;
}

enum SlotState : uint8_t
{
	kSlotFree,		// [Doruk-Aksoy] Waiting in the free queue.
	kSlotLive,		// [Doruk-Aksoy] Holding an actor of the current level.
	kSlotParked,	// [Doruk-Aksoy] Holding an actor of a hub map the player left, until it comes back.
	kSlotRetired,	// [Doruk-Aksoy] Its generation ran out, so it is never given out again.
};

// [Doruk-Aksoy] One of the values a script attached to an actor, its key a name number.
struct DataPair
{
	int key;
	int32_t value;
};

// [Doruk-Aksoy] The most keys one actor carries.
constexpr size_t kMaxDataKeys = 64;

struct SlotEntry
{
	uint32_t generation;
	SlotState state;
	bool temporary;			// [Doruk-Aksoy] A live slot whose reference ends at its actor's first tick unless made lasting; not saved.
	int map;				// [Doruk-Aksoy] The hub map a parked slot waits for.
	const void *actor;		// [Doruk-Aksoy] A live slot's actor; not saved.
	std::vector<DataPair> data;	// [Doruk-Aksoy] Its actor's key/value store, in the order keys were first set.
	actorsync::SyncMarks sync;	// [Doruk-Aksoy] Its class's synced keys among them; not saved.
};

enum DataResult
{
	kDataSet,
	kDataFull,		// [Doruk-Aksoy] A new key past kMaxDataKeys, less those kept for its class's synced keys.
	kDataNoSlot,	// [Doruk-Aksoy] The slot holds no live actor.
	kDataNoKey,		// [Doruk-Aksoy] Key 0, which names no key.
};

// [Doruk-Aksoy] Everything a savegame keeps of the table: each slot past 0 in order, the free queue, and each hub map's last visit.
struct TableState
{
	std::vector<SlotEntry> slots;
	std::vector<uint32_t> freeQueue;
	std::vector<int> visitMaps;
	std::vector<uint64_t> visitTimes;
	uint64_t clock;
};

// [Doruk-Aksoy] The savegame chunk for a table whose map and data keys are 1-based indices into `names`, since name numbers change between runs.
std::vector<uint8_t> ComputeEncodeTable(const TableState &state, const std::vector<std::string> &names);

// [Doruk-Aksoy] A chunk read back, false when it is too short or of another version.
bool ComputeDecodeTable(const uint8_t *data, size_t size, TableState &state, std::vector<std::string> &names);

// [Doruk-Aksoy] Every map key in `state` passed through `remap`, 0 staying 0.
template <class Remap>
void ComputeRemapMaps(TableState &state, Remap remap)
{
	for (SlotEntry &entry : state.slots)
		if (entry.map != 0)
			entry.map = remap(entry.map);
	for (int &map : state.visitMaps)
		map = remap(map);
}

// [Doruk-Aksoy] Every data key in `state` passed through `remap`.
template <class Remap>
void ComputeRemapDataKeys(TableState &state, Remap remap)
{
	for (SlotEntry &entry : state.slots)
		for (DataPair &pair : entry.data)
			pair.key = remap(pair.key);
}

// [Doruk-Aksoy] One machine's handle table over opaque actor pointers: slots given out oldest first, retired when their generation runs out, parked while their hub map is away.
class HandleTable
{
public:
	// [Doruk-Aksoy] `capacity` is the highest slot handed out, kMaxSlot unless a test wants a smaller table.
	explicit HandleTable(uint32_t capacity = kMaxSlot);

	// [Doruk-Aksoy] A slot for `actor`, or 0 when none is left; `releasedMap` names the hub map whose slots were released to make room, else 0.
	uint32_t Acquire(const void *actor, int &releasedMap, bool temporary = false);

	// [Doruk-Aksoy] A temporary slot's reference lasts from now on; false when it did already.
	bool MakeLasting(uint32_t slot);
	bool IsTemporary(uint32_t slot) const { return slot < count_ && slots_[slot].temporary; }
	// [Doruk-Aksoy] How many slots are temporary, 0 on nearly every tic.
	uint32_t Temporaries() const { return temporaries_; }

	// [Doruk-Aksoy] The handle a live or parked slot answers to now, or 0.
	int32_t HandleOf(uint32_t slot) const;
	// [Doruk-Aksoy] The same for a slot whose reference lasts, 0 for a temporary one.
	int32_t LastingHandleOf(uint32_t slot) const { return IsTemporary(slot) ? 0 : HandleOf(slot); }

	// [Doruk-Aksoy] The actor a handle names, or null once it is gone, parked or another generation's.
	const void *Resolve(int32_t handle) const;

	// [Doruk-Aksoy] The slot's actor is gone: its handles go stale and the slot waits in the queue, or retires.
	void Release(uint32_t slot);

	// [Doruk-Aksoy] The slot's actor leaves with hub map `map`, which keeps it until the map comes back.
	void Park(uint32_t slot, int map);

	// [Doruk-Aksoy] A saved actor comes back on `slot`, live again; false when the slot was released meanwhile.
	bool Attach(uint32_t slot, const void *actor);

	// [Doruk-Aksoy] After a load, every live slot no actor came back for released.
	void ReleaseUnattached();

	// [Doruk-Aksoy] Hub map `map` was entered now, for the release-oldest valve.
	void Visit(int map);

	// [Doruk-Aksoy] Every slot parked for `map`, or for every map, released.
	void ReleaseParked(int map);
	void ReleaseAllParked();

	// [Doruk-Aksoy] Every slot free, every generation 0: a new game, where no variable can hold a handle.
	void Reset();

	// [Doruk-Aksoy] The live slot's value under `key` set, a new key going last; key 0 is never stored, and a key in `keys`, the actor's synced ones, always has room.
	DataResult SetData(uint32_t slot, int key, int32_t value, const actorsync::SyncKeys *keys = nullptr);

	// [Doruk-Aksoy] The live slot's value under `key` into `value`, false when unset or for key 0.
	bool GetData(uint32_t slot, int key, int32_t &value) const;

	// [Doruk-Aksoy] The live slot's key `key` removed, key 0 removing every key, or all its keys.
	void ClearData(uint32_t slot, int key, const actorsync::SyncKeys *keys = nullptr);
	// [Doruk-Aksoy] The live slot's keys but those in `keys` removed.
	void ClearLocalData(uint32_t slot, const actorsync::SyncKeys &keys);
	void ClearAllData(uint32_t slot);

	// [Doruk-Aksoy] The live slot's synced keys as they stand, whose change is then no longer news.
	actorsync::SyncMarks TakeSyncMarks(uint32_t slot);

	// [Doruk-Aksoy] The live slot's synced keys found again among its values, for an actor back from a savegame or its hub map.
	void FindSyncMarks(uint32_t slot, const actorsync::SyncKeys *keys);

	uint32_t Capacity() const { return capacity_; }
	// [Doruk-Aksoy] How many slots past 0 are in `state`.
	size_t CountState(SlotState state) const;

	TableState Save() const;
	// [Doruk-Aksoy] The table as saved, its live slots waiting for Attach.
	void Load(const TableState &state);

private:
	uint32_t capacity_;
	std::vector<SlotEntry> slots_;	// [Doruk-Aksoy] Index 0 is never used.
	uint32_t count_ = 0;	// [Doruk-Aksoy] slots_.size(), kept so Resolve's bound check needs no divide by the entry's size.
	uint32_t temporaries_ = 0;
	std::deque<uint32_t> free_;
	std::vector<int> visitMaps_;
	std::vector<uint64_t> visitTimes_;
	uint64_t clock_;

	int OldestParkedMap() const;
	bool IsLive(uint32_t slot) const { return slot != 0 && slot < slots_.size() && slots_[slot].state == kSlotLive; }
	// [Doruk-Aksoy] The one way slots_ grows, keeping count_ in step.
	void Grow(const SlotEntry &entry);
};

inline int32_t HandleTable::HandleOf(uint32_t slot) const
{
	if (slot == 0 || slot >= count_)
		return 0;
	const SlotEntry &entry = slots_[slot];
	return entry.state == kSlotLive || entry.state == kSlotParked ? ComputeHandle(slot, entry.generation) : 0;
}

inline const void *HandleTable::Resolve(int32_t handle) const
{
	// [Doruk-Aksoy] Either sign by one unsigned negation, the marker flipped off so a value without it (a TID, INT32_MIN) fails the generation compare.
	const uint32_t named = (handle < 0 ? 0u - static_cast<uint32_t>(handle) : static_cast<uint32_t>(handle)) ^ kRefMarker;
	const uint32_t slot = named & kMaxSlot;
	if (slot == 0 || slot >= count_)
		return nullptr;
	const SlotEntry &entry = slots_[slot];
	return entry.state == kSlotLive && entry.generation == (named >> kSlotBits) ? entry.actor : nullptr;
}

}} // namespace zx::acshandles

#endif
