// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

#include "features/net-snapshot/computation/flags_compute.h"

using namespace zx::netsnapshot;

namespace {

struct FlagBit { int word; uint32_t bit; };

// [Kaori-Chani] What ghostactor.cpp sets on a mirror: the parking and link bits, the life bits a
// corpse clears, NOINTERACTION, and RF_INVISIBLE from misc.
const FlagBit kForced[] =
{
	{ SNAPFW_FLAGS, SNAP_MF_NOBLOCKMAP | SNAP_MF_NOGRAVITY | SNAP_MF_NOCLIP },
	{ SNAPFW_FLAGS, SNAP_MF_SHOOTABLE | SNAP_MF_SOLID },
	{ SNAPFW_FLAGS5, SNAP_MF5_NOINTERACTION },
	{ SNAPFW_RENDERFLAGS, SNAP_RF_INVISIBLE },
};

// [Kaori-Chani] The engine-internal list, each bit checked against A_ChangeFlag's flag table,
// DeHackEd's and MBF21's changers, SetActorProperty and every legacy SetThingFlags sender.
const FlagBit kInternal[] =
{
	// [Kaori-Chani] SetState's copy of the state's bright bit on both ends, which leads every
	// report; Hexen's electrocute, which legacy never sent either, is lost.
	{ SNAPFW_RENDERFLAGS, SNAP_RF_FULLBRIGHT },
	// [Kaori-Chani] A_Chase's and A_Look's recursion guard, outside DeHackEd's direct mask.
	{ SNAPFW_FLAGS, SNAP_MF_INCHASE },
	// [Kaori-Chani] Set and cleared by the movement code as an actor rests on another.
	{ SNAPFW_FLAGS2, SNAP_MF2_ONMOBJ },
	// [Kaori-Chani] A scroller's mark that it moved the actor this tic.
	{ SNAPFW_FLAGS4, SNAP_MF4_SCROLLMOVE },
	// [Kaori-Chani] A_PainAttack's push of a spawned skull, cleared once it lands.
	{ SNAPFW_FLAGS4, SNAP_MF4_VFRICTION },
	// [Kaori-Chani] Set and cleared around one P_DoNewChaseDir call, which no capture falls inside.
	{ SNAPFW_FLAGS5, SNAP_MF5_AVOIDINGDROPOFF },
	// [Kaori-Chani] MBF's arming of a touchy thing come to rest, which its own tick sets.
	{ SNAPFW_FLAGS6, SNAP_MF6_ARMED },
	// [Kaori-Chani] P_TryMove's guard while it runs, and d_dehacked's load-time mark on a class.
	{ SNAPFW_FLAGS6, SNAP_MF6_INTRYMOVE },
	// [Kaori-Chani] Set at spawn and cleared on the first tick, where a NoDelay action runs.
	{ SNAPFW_FLAGS7, SNAP_MF7_HANDLENODELAY },
};

// [Kaori-Chani] The census's forced bits in index order, kForced's bits one by one.
struct ForcedBit { int word; uint32_t bit; const char* name; };
const ForcedBit kForcedBits[SNAP_FORCED_BITS] =
{
	{ SNAPFW_FLAGS, SNAP_MF_SOLID, "SOLID" },
	{ SNAPFW_FLAGS, SNAP_MF_SHOOTABLE, "SHOOTABLE" },
	{ SNAPFW_FLAGS, SNAP_MF_NOBLOCKMAP, "NOBLOCKMAP" },
	{ SNAPFW_FLAGS, SNAP_MF_NOGRAVITY, "NOGRAVITY" },
	{ SNAPFW_FLAGS, SNAP_MF_NOCLIP, "NOCLIP" },
	{ SNAPFW_FLAGS5, SNAP_MF5_NOINTERACTION, "NOINTERACTION" },
	{ SNAPFW_RENDERFLAGS, SNAP_RF_INVISIBLE, "INVISIBLE" },
};
// [Kaori-Chani] SOLID's and SHOOTABLE's indices, the life bits a corpse clears.
const uint32_t kForcedLife = (1u << 0) | (1u << 1);

uint32_t flag_Collect(const FlagBit* pList, unsigned int n, int word)
{
	uint32_t bits = 0;
	for (unsigned int i = 0; i < n; ++i)
	{
		if (pList[i].word == word)
			bits |= pList[i].bit;
	}
	return bits;
}

} // namespace

uint32_t zx::netsnapshot::ComputeFlagForced(int word)
{
	return flag_Collect(kForced, sizeof(kForced) / sizeof(kForced[0]), word);
}

uint32_t zx::netsnapshot::ComputeFlagInternal(int word)
{
	return flag_Collect(kInternal, sizeof(kInternal) / sizeof(kInternal[0]), word);
}

uint32_t zx::netsnapshot::ComputeFlagCarried(int word)
{
	if ((word < 0) || (word >= SNAPFW_COUNT))
		return 0;
	uint32_t left = ComputeFlagForced(word) | ComputeFlagInternal(word);
	if (word == SNAPFW_FLAGS)
		left |= SNAP_MF_FRIENDLY;
	return ~left;
}

void zx::netsnapshot::ComputeFlagCapture(const uint32_t actor[SNAP_FLAGWORDS],
	const uint32_t cls[SNAP_FLAGWORDS], SnapFlagWords& out)
{
	for (int k = 0; k < SNAP_FLAGWORDS; ++k)
		out.w[k] = (actor[k] ^ cls[k]) & ComputeFlagCarried(k);
}

uint32_t zx::netsnapshot::ComputeFlagApply(int word, uint32_t mirror, uint32_t cls,
	uint32_t carriedXor)
{
	const uint32_t carried = ComputeFlagCarried(word);
	return (mirror & ~carried) | ((cls ^ carriedXor) & carried);
}

uint32_t zx::netsnapshot::ComputeStopWord(int word, uint32_t mirror, uint32_t cls)
{
	const uint32_t carried = ComputeFlagCarried(word);
	return (mirror & carried) | (cls & ~carried);
}

void zx::netsnapshot::ComputeFlagBitTally(const SnapFlagWords& was, const SnapFlagWords& now,
	uint64_t counts[SNAP_FLAGWORDS][32])
{
	for (int k = 0; k < SNAP_FLAGWORDS; ++k)
	{
		const uint32_t changed = was.w[k] ^ now.w[k];
		for (int b = 0; (b < 32) && ((changed >> b) != 0); ++b)
		{
			if (changed & (1u << b))
				++counts[k][b];
		}
	}
}

unsigned int zx::netsnapshot::ComputeFlagBitTop(const uint64_t counts[SNAP_FLAGWORDS][32],
	SnapFlagBitCount* out, unsigned int max)
{
	unsigned int n = 0;
	for (int k = 0; k < SNAP_FLAGWORDS; ++k)
	{
		for (int b = 0; b < 32; ++b)
		{
			const uint64_t recs = counts[k][b];
			if (recs == 0)
				continue;
			// [Kaori-Chani] An insertion into the sorted list, a later equal behind an earlier one.
			unsigned int at = n;
			while ((at > 0) && (out[at - 1].recs < recs))
				--at;
			if (at >= max)
				continue;
			const unsigned int last = (n < max) ? n : (max - 1);
			for (unsigned int i = last; i > at; --i)
				out[i] = out[i - 1];
			out[at].word = k;
			out[at].bit = 1u << b;
			out[at].recs = recs;
			if (n < max)
				++n;
		}
	}
	return n;
}

uint32_t zx::netsnapshot::ComputeForcedPack(const uint32_t words[SNAP_FLAGWORDS])
{
	uint32_t packed = 0;
	for (int i = 0; i < SNAP_FORCED_BITS; ++i)
	{
		if (words[kForcedBits[i].word] & kForcedBits[i].bit)
			packed |= 1u << i;
	}
	return packed;
}

uint32_t zx::netsnapshot::ComputeForcedChanged(uint32_t was, uint32_t now, bool corpseWas,
	bool corpseNow)
{
	uint32_t changed = was ^ now;
	// [Kaori-Chani] A death clears SHOOTABLE with the corpse bit, and A_Unblock SOLID tics later.
	if (corpseNow)
		changed &= ~(kForcedLife & was & ~now);
	// [Kaori-Chani] A raise restores both from the class as it clears the corpse bit.
	if (corpseWas && !corpseNow)
		changed &= ~(kForcedLife & ~was & now);
	return changed;
}

void zx::netsnapshot::ComputeForcedTally(uint32_t changed, uint32_t classId,
	SnapForcedTally& tally)
{
	for (int i = 0; i < SNAP_FORCED_BITS; ++i)
	{
		if ((changed & (1u << i)) == 0)
			continue;
		++tally.changes[i];
		unsigned int k = 0;
		while ((k < tally.nClasses[i]) && (tally.classes[i][k].classId != classId))
			++k;
		if (k < tally.nClasses[i])
			++tally.classes[i][k].changes;
		else if (k < SNAP_FORCED_CLASSES)
		{
			tally.classes[i][k].classId = classId;
			tally.classes[i][k].changes = 1;
			++tally.nClasses[i];
		}
		else
			++tally.others[i];
	}
}

unsigned int zx::netsnapshot::ComputeForcedTop(const SnapForcedTally& tally, int bit,
	SnapForcedClassCount* out, unsigned int max)
{
	if ((bit < 0) || (bit >= SNAP_FORCED_BITS))
		return 0;
	unsigned int n = 0;
	for (unsigned int k = 0; k < tally.nClasses[bit]; ++k)
	{
		const SnapForcedClassCount c = tally.classes[bit][k];
		// [Kaori-Chani] An insertion into the sorted list, a later equal behind an earlier one.
		unsigned int at = n;
		while ((at > 0) && (out[at - 1].changes < c.changes))
			--at;
		if (at >= max)
			continue;
		const unsigned int last = (n < max) ? n : (max - 1);
		for (unsigned int i = last; i > at; --i)
			out[i] = out[i - 1];
		out[at] = c;
		if (n < max)
			++n;
	}
	return n;
}

const char* zx::netsnapshot::ComputeForcedBitName(int bit)
{
	return ((bit >= 0) && (bit < SNAP_FORCED_BITS)) ? kForcedBits[bit].name : "?";
}

const char* zx::netsnapshot::ComputeFlagWordName(int word)
{
	static const char* const kNames[SNAPFW_COUNT] =
	{
		"flags", "flags2", "flags3", "flags4", "flags5", "flags6", "flags7", "flags8", "flags9",
		"mvFlags", "fua_flags", "renderflags", "BounceFlags", "renderflags2",
	};
	return ((word >= 0) && (word < SNAPFW_COUNT)) ? kNames[word] : "?";
}
