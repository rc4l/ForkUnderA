// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/subtic/computation/phase_compute.h"
#include "features/subtic/computation/subtic_compute.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cctype>
#include <cstring>

namespace zx { namespace subtic {

namespace {

const char *const kPhaseNames[PHASE_Count] = {
	"",
	"Spawn", "Idle", "See", "Melee", "Missile", "Pain", "Death", "XDeath", "Burn", "Ice",
	"Disintegrate", "Raise", "Heal", "Crash", "Crush", "Wound", "Greet",
	"Select", "Deselect", "Ready", "Fire", "AltFire", "Hold", "AltHold", "Reload", "Zoom",
	"User1", "User2", "User3", "User4",
};

// [Doruk-Aksoy] Whether the label's first part, up to a dot or its end, is name, ignoring case.
bool FirstPartIs(const char *label, const char *name)
{
	size_t i = 0;
	for (; name[i] != 0; i++)
	{
		if (std::tolower((unsigned char)label[i]) != std::tolower((unsigned char)name[i]))
			return false;
	}
	return label[i] == 0 || label[i] == '.';
}

} // namespace

Phase ComputeLabelPhase(const char *label)
{
	if (label == nullptr || label[0] == 0)
		return PHASE_None;
	for (int p = PHASE_None + 1; p < PHASE_Count; p++)
	{
		if (FirstPartIs(label, kPhaseNames[p]))
			return (Phase)p;
	}
	return PHASE_None;
}

void ComputeSortPhaseEntries(PhaseEntry *entries, size_t count)
{
	std::sort(entries, entries + count, [](const PhaseEntry &a, const PhaseEntry &b) {
		return a.frame != b.frame ? a.frame < b.frame : a.phase < b.phase;
	});
}

static_assert(PHASE_Count <= 32, "a merged entry's phases are bits of a uint32_t");

size_t ComputeMergePhaseEntries(PhaseEntry *entries, size_t count)
{
	size_t kept = 0;
	for (size_t i = 0; i < count; i++)
	{
		const uint32_t bit = 1u << entries[i].phase;
		if (kept > 0 && entries[kept - 1].frame == entries[i].frame)
			entries[kept - 1].phases |= bit;
		else
		{
			entries[kept] = entries[i];
			entries[kept].phases = bit;
			kept++;
		}
	}
	return kept;
}

Phase ComputeDecidingPhase(const PhaseEntry &entry, int32_t (*factorOf)(const void *context, Phase phase), const void *context)
{
	if ((entry.phases & ~(1u << entry.phase)) == 0)
		return entry.phase;
	for (int p = PHASE_None + 1; p < PHASE_Count; p++)
	{
		if ((entry.phases & (1u << p)) != 0 && factorOf(context, (Phase)p) != 65536)
			return (Phase)p;
	}
	return entry.phase;
}

Phase ComputeEnteredPhase(const PhaseEntry *entries, size_t count, uintptr_t frame, Phase current)
{
	const PhaseEntry *end = entries + count;
	const PhaseEntry *it = std::lower_bound(entries, end, frame, [](const PhaseEntry &e, uintptr_t f) { return e.frame < f; });
	return it != end && it->frame == frame ? it->phase : current;
}

int32_t ComputeRunLength(RunStep (*step)(void *context, int index), void *context)
{
	int64_t total = 0;
	for (int i = 0; i < kMaxRunFrames; i++)
	{
		const RunStep s = step(context, i);
		if (s.end || s.duration < 0 || (i > 0 && s.labelled))
			break;
		total += s.duration;
		if (total > INT32_MAX)
			return INT32_MAX;
	}
	return (int32_t)total;
}

int32_t ComputeMinTicsFactor(int32_t factor, int32_t runLength, int32_t minTics)
{
	if (factor >= 65536 || runLength <= 0 || minTics <= 0)
		return factor;
	if ((((int64_t)runLength * factor) >> 16) >= minTics)
		return factor;
	const int64_t needed = ((int64_t)minTics * 65536 + runLength - 1) / runLength;
	return needed >= 65536 ? 65536 : (int32_t)needed;
}

int32_t ComputeOwnMinTicsFromFixed(int32_t fixedTics)
{
	if (fixedTics < 0)
		return kNoOwnMinTics;
	return fixedTics > kMaxWholeTics * 65536 ? kMaxWholeTics * 65536 : fixedTics;
}

int32_t ComputeOwnMinTicsFromTics(double tics)
{
	if (!(tics >= 0))
		return kNoOwnMinTics;
	return tics >= kMaxWholeTics ? kMaxWholeTics * 65536 : (int32_t)std::floor(tics * 65536 + 0.5);
}

int32_t ComputeEffectiveMinTics(int32_t own, int32_t pawn, int32_t classMin)
{
	return own >= 0 ? own : pawn >= 0 ? pawn : classMin;
}

void ComputeResolvePhaseValues(const PhaseValue *lines, size_t count, int32_t values[PHASE_Count])
{
	bool hasAll = false;
	int32_t all = 0;
	for (size_t i = 0; i < count; i++)
	{
		if (lines[i].phase == PHASE_All)
		{
			hasAll = true;
			all = lines[i].value;
		}
	}
	for (int p = 0; p < PHASE_Count; p++)
	{
		bool own = false;
		for (size_t i = 0; i < count; i++)
		{
			if (lines[i].phase == p)
			{
				values[p] = lines[i].value;
				own = true;
			}
		}
		if (!own && hasAll)
			values[p] = all;
	}
}

int32_t ComputeMulFactor(int32_t a, int32_t b)
{
	return ComputeClampFactor(((int64_t)a * b) >> 16);
}

int ComputePrecedingEntry(const PhaseEntry *entries, size_t count, uintptr_t frame)
{
	const PhaseEntry *end = entries + count;
	const PhaseEntry *it = std::upper_bound(entries, end, frame, [](uintptr_t f, const PhaseEntry &e) { return f < e.frame; });
	if (it == entries)
		return -1;
	--it;
	// [Doruk-Aksoy] Of several labels on that frame, the first in sort order, as ComputeEnteredPhase picks.
	while (it != entries && (it - 1)->frame == it->frame)
		--it;
	return (int)(it - entries);
}

bool ComputeIsFiringPhase(Phase phase)
{
	return phase == PHASE_Fire || phase == PHASE_AltFire || phase == PHASE_Hold || phase == PHASE_AltHold;
}

}} // namespace zx::subtic
