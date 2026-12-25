// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_ACTORSYNC_COMPUTE_H
#define ZX_ACTORSYNC_COMPUTE_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace zx { namespace actorsync {

// [Doruk-Aksoy] The most synced keys a class carries, inherited ones included, so each mask on the wire is one byte.
constexpr int kMaxSyncKeys = 8;

// [Doruk-Aksoy] A class's synced actor-data keys as name numbers, its parent's first, each named on the wire by its place here.
struct SyncKeys
{
	int count;
	int names[kMaxSyncKeys];
};

// [Doruk-Aksoy] One actor's synced keys by their places: which are set, which of those aren't zero, and whether any changed since last asked.
struct SyncMarks
{
	uint8_t set;
	uint8_t nonzero;
	bool changed;
};

// [Doruk-Aksoy] A key's place among a class's synced keys, -1 for one it doesn't sync or a class with none.
int ComputeSyncPlace(const SyncKeys *keys, int name);

// [Doruk-Aksoy] How many of an actor's `total` keys the ones its class doesn't sync may take.
size_t ComputeLocalKeyRoom(const SyncKeys *keys, size_t total);

// [Doruk-Aksoy] One `Class Name { key ... }` block of a FUASYNC lump.
struct SyncBlock
{
	std::string className;
	std::vector<std::string> keys;
	int line;
};

// [Doruk-Aksoy] What a FUASYNC lump says, and what it could not read, each with its line.
struct SyncLump
{
	std::vector<SyncBlock> blocks;
	std::vector<std::string> errors;
};

// [Doruk-Aksoy] Reads a FUASYNC lump, `Class` in any case, names bare or quoted, with // and /* */ comments; a block it cannot read is left out whole.
SyncLump ComputeParseSyncLump(const char *text, size_t length);

// [Doruk-Aksoy] Adds a class's own keys after its inherited ones, one it already has once, and returns those past the cap, left out.
std::vector<int> ComputeAddSyncKeys(SyncKeys &keys, const std::vector<int> &own);

// [Doruk-Aksoy] What a class's network flags mean for the keys declared on it.
enum SyncClassKind
{
	kSyncs,				// [Doruk-Aksoy] Networked as it is.
	kSyncsOnceNetworked,	// [Doruk-Aksoy] Has no NetID or no server copy until those flags are taken off it.
	kSyncsNoPlayer,		// [Doruk-Aksoy] A player class, whose own client has no copy to give the keys to.
	kSyncsNoCopy,		// [Doruk-Aksoy] +SERVERSIDEONLY, which no client has a copy of.
};
SyncClassKind ComputeSyncClassKind(bool player, bool serverSideOnly, bool clientSideOnly, bool noNetID);

// [Doruk-Aksoy] The generation a capture gives an actor's synced keys, 0 with none set, moving `counter`, its NetID's own, on a change so no two sets of values share one.
uint16_t ComputeSyncGeneration(uint16_t &counter, bool changed, bool anySet);

}} // namespace zx::actorsync

#endif
