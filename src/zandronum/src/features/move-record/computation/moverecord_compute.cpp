// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/move-record/computation/moverecord_compute.h"

namespace zx { namespace moverecord {

namespace {

uint32_t ChaseBits(int word)
{
	if (word == netsnapshot::SNAPFW_FLAGS)
		return kMF_JUSTHIT | kMF_JUSTATTACKED | kMF_INCHASE | kMF_INFLOAT;
	if (word == netsnapshot::SNAPFW_FLAGS4)
		return kMF4_INCOMBAT;
	if (word == netsnapshot::SNAPFW_FUAFLAGS)
		return kFUAF_HELD;
	return 0;
}

MoveLogEntry *EntryOf(MoveLog &log, int field)
{
	for (int i = 0; i < log.count; ++i)
		if (log.entries[i].field == field)
			return &log.entries[i];
	return NULL;
}

void RemoveEntry(MoveLog &log, MoveLogEntry *entry)
{
	*entry = log.entries[--log.count];
}

} // namespace

int ComputeFlagWordSet(int field)
{
	// [Doruk-Aksoy] Indexed by SNAPFW_*, the order ReadFlagWords fills; the tests check every word has a set of its own.
	static const int kSets[netsnapshot::SNAPFW_COUNT] = {
		kSetFlags, kSetFlags2, kSetFlags3, kSetFlags4, kSetFlags5, kSetFlags6, kSetFlags7, kSetFlags8, kSetFlags9,
		kSetMvFlags, kSetFuaFlags, kSetRenderFlags, kSetBounceFlags, kSetRenderFlags2,
	};
	return field >= 0 && field < netsnapshot::SNAPFW_COUNT ? kSets[field] : kSetUnknown;
}

bool ComputeFieldIsWhole(int field)
{
	return field >= kFieldAlpha && field < kFieldCount;
}

uint64_t ComputeFieldLoggable(int field)
{
	if (ComputeFieldIsWhole(field))
		return ~0ull;
	if (field < 0 || field >= netsnapshot::SNAPFW_COUNT)
		return 0;
	return (uint64_t)(uint32_t)~(netsnapshot::ComputeFlagInternal(field) | ChaseBits(field));
}

bool ComputeNoteChange(MoveLog &log, int field, uint64_t before, uint64_t after)
{
	const bool whole = ComputeFieldIsWhole(field);
	const uint64_t changed = whole ? (before != after ? ~0ull : 0) : (before ^ after) & ComputeFieldLoggable(field);
	if (changed == 0)
		return false;
	MoveLogEntry *entry = EntryOf(log, field);
	if (entry == NULL)
	{
		entry = &log.entries[log.count++];
		entry->field = field;
		entry->mask = entry->original = entry->left = 0;
	}
	const uint64_t fresh = changed & ~entry->mask;
	entry->original = (entry->original & ~fresh) | (before & fresh);
	entry->mask |= fresh;
	entry->left = (entry->left & ~changed) | (after & changed);
	// [Doruk-Aksoy] Bits the move put back as they were leave the log, so a move that tidies up after itself leaves nothing.
	const uint64_t back = whole ? (after == entry->original ? ~0ull : 0) : changed & ~(after ^ entry->original);
	entry->mask &= ~back;
	if (entry->mask == 0)
		RemoveEntry(log, entry);
	return true;
}

uint64_t ComputeRestoredValue(const MoveLogEntry &entry, uint64_t live)
{
	if (ComputeFieldIsWhole(entry.field))
		return live == entry.left ? entry.original : live;
	const uint64_t still = entry.mask & ~(live ^ entry.left);
	return (live & ~still) | (entry.original & still);
}

bool ComputeInSpan(ptrdiff_t offset, int length)
{
	return offset >= 0 && offset < length;
}

}} // namespace zx::moverecord
