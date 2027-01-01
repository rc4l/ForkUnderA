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

// [Kaori-Chani] The forced bits the wire still carries, as the server's stops and smoke read them.
const FlagBit kForcedCarried[] =
{
	{ SNAPFW_FLAGS5, SNAP_MF5_NOINTERACTION },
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
	const uint32_t forcedCarried = flag_Collect(kForcedCarried,
		sizeof(kForcedCarried) / sizeof(kForcedCarried[0]), word);
	uint32_t left = (ComputeFlagForced(word) & ~forcedCarried) | ComputeFlagInternal(word);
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
	const uint32_t taken = ComputeFlagCarried(word) & ~ComputeFlagForced(word);
	return (mirror & ~taken) | ((cls ^ carriedXor) & taken);
}

uint32_t zx::netsnapshot::ComputeFlagServerWord(int word, uint32_t cls, uint32_t carriedXor)
{
	const uint32_t server = cls ^ (carriedXor & ComputeFlagCarried(word));
	const bool bDied = (word == SNAPFW_FLAGS) && ((server & ~cls & SNAP_MF_CORPSE) != 0);
	return bDied ? (server & ~SNAP_MF_SHOOTABLE) : server;
}

uint32_t zx::netsnapshot::ComputeStopWord(int word, uint32_t mirror, uint32_t cls,
	uint32_t carriedXor)
{
	const uint32_t own = ComputeFlagCarried(word) & ~ComputeFlagForced(word);
	return (mirror & own) | (ComputeFlagServerWord(word, cls, carriedXor) & ~own);
}

uint32_t zx::netsnapshot::ComputeFlagFollowed(int word)
{
	const uint32_t taken = ComputeFlagCarried(word) & ~ComputeFlagForced(word);
	return (word == SNAPFW_FLAGS) ? ((taken | SNAP_MF_FRIENDLY) & ~(SNAP_MF_NOSECTOR | SNAP_MF_MISSILE)) : taken;
}

