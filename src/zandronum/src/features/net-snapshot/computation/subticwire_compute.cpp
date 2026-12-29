// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/net-snapshot/computation/subticwire_compute.h"
#include "features/subtic/computation/subtic_compute.h"

#include <cstring>

namespace zx { namespace netsnapshot {

using namespace zx::subtic;

BYTE ComputeWirePhase(bool tracked, uint8_t phase)
{
	return (BYTE)((tracked && phase < PHASE_Count ? phase : kWireUntracked) + 1);
}

BYTE ComputeWireCarry(int carry)
{
	return (BYTE)((carry > 0 && carry < kOne ? carry : 0) >> 8);
}

uint8_t ComputeToldPhase(BYTE subPhase)
{
	return subPhase >= 1 && subPhase <= PHASE_Count ? (uint8_t)(subPhase - 1) : kWireUntracked;
}

int ComputeToldCarry(BYTE subCarry)
{
	return (int)subCarry << 8;
}

bool ComputeCarryOffTold(int carry, BYTE subCarry)
{
	return ComputeWireCarry(carry) != subCarry;
}

SnapPhaseValues ComputePhaseValuesOf(const int32_t *values, int32_t neutral, uint32_t frameSet)
{
	SnapPhaseValues v;
	memset(&v, 0, sizeof(v));
	for (int p = 0; values != nullptr && p < PHASE_Count; p++)
	{
		if (values[p] == neutral)
			continue;
		v.set |= 1u << p;
		v.v[p] = values[p];
	}
	v.frame = v.set & frameSet;
	return v;
}

namespace {

// [Doruk-Aksoy] A told block into per-phase values, minimums or speeds sanitised as each is loaded from a save.
bool ValuesFromWire(const SnapPhaseValues &told, bool minimums, int32_t out[PHASE_Count])
{
	const int32_t neutral = minimums ? kNoOwnMinTics : kOne;
	bool any = false;
	for (int p = 0; p < PHASE_Count; p++)
	{
		const bool set = (told.set & (1u << p)) != 0;
		out[p] = !set ? neutral : minimums ? ComputeOwnMinTicsFromFixed(told.v[p]) : ComputeClampFactor(told.v[p]);
		any |= out[p] != neutral;
	}
	return any;
}

} // namespace

bool ComputeSpeedsFromWire(const SnapPhaseValues &told, int32_t out[PHASE_Count])
{
	return ValuesFromWire(told, false, out);
}

bool ComputeMinTicsFromWire(const SnapPhaseValues &told, int32_t out[PHASE_Count])
{
	return ValuesFromWire(told, true, out);
}

zx::subtic::TimingTold ComputeToldBlock(const SnapPhaseValues &told, const int32_t out[PHASE_Count])
{
	const zx::subtic::TimingTold block = { out, told.set & kAllPhaseBits, told.frame & told.set & kAllPhaseBits };
	return block;
}

SnapWeaponTiming ComputeWeaponTimingOf(WORD classId, const int32_t *speeds, const int32_t *minTics,
	uint32_t speedsFrame, uint32_t minTicsFrame)
{
	SnapWeaponTiming w;
	w.classId = classId;
	w.speeds = ComputePhaseValuesOf(speeds, kOne, speedsFrame);
	w.minTics = ComputePhaseValuesOf(minTics, kNoOwnMinTics, minTicsFrame);
	w.which = (BYTE)((w.speeds.set != 0 ? SNAP_PROPS4_SPEEDS : 0) | (w.minTics.set != 0 ? SNAP_PROPS4_MINTICS : 0));
	return w;
}

unsigned int ComputeWeaponTimingBytes(const SnapWeaponTiming &w)
{
	return 3 + ((w.which & SNAP_PROPS4_SPEEDS) ? PhaseValuesBytes(w.speeds.set, w.speeds.frame) : 0)
		+ ((w.which & SNAP_PROPS4_MINTICS) ? PhaseValuesBytes(w.minTics.set, w.minTics.frame) : 0);
}

void ComputeHeldWeaponOrder(int count, int ready, int pending, int order[])
{
	int n = 0;
	if (ready >= 0 && ready < count)
		order[n++] = ready;
	if (pending >= 0 && pending < count && pending != ready)
		order[n++] = pending;
	for (int i = 0; i < count; i++)
		if (i != ready && i != pending)
			order[n++] = i;
}

bool ComputeAddHeldWeapon(SnapTiming &t, const SnapWeaponTiming &w, unsigned int &room)
{
	const unsigned int bytes = ComputeWeaponTimingBytes(w);
	if (t.weaponCount >= SNAP_PROPS_WEAPONS_MAX || bytes > room)
	{
		t.more = true;
		return false;
	}
	t.weapons[t.weaponCount++] = w;
	room -= bytes;
	return true;
}

BYTE ComputeTimingFlags(const SnapTiming &t)
{
	return (BYTE)((t.speeds.set != 0 ? SNAP_PROPS4_SPEEDS : 0) | (t.minTics.set != 0 ? SNAP_PROPS4_MINTICS : 0)
		| (t.weaponCount != 0 || t.more ? SNAP_PROPS4_WEAPONS : 0));
}

int ComputeToldWeapon(const SnapTiming &t, WORD classId)
{
	for (int w = 0; w < t.weaponCount && w < SNAP_PROPS_WEAPONS_MAX; w++)
		if (t.weapons[w].classId == classId)
			return w;
	return -1;
}

}} // namespace zx::netsnapshot
