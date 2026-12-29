// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// Description: Sub-tic frame durations on the snapshot wire: a record's phase
// and carry, and a props set's own speeds, minimums and held weapons', packed
// and taken back. Pure.
//

#ifndef ZX_NETSNAPSHOT_SUBTICWIRE_COMPUTE_H
#define ZX_NETSNAPSHOT_SUBTICWIRE_COMPUTE_H

#include "features/net-snapshot/format.h"
#include "features/subtic/computation/phase_compute.h"
#include "features/subtic/computation/subtic_compute.h"
#include "features/subtic/computation/told_compute.h"

#include <cstdint>

namespace zx { namespace netsnapshot {

// [Doruk-Aksoy] The phase byte a record tells for an actor that tracks none yet, one past the last phase.
const uint8_t kWireUntracked = zx::subtic::PHASE_Count;

// [Doruk-Aksoy] A record's phase as its state holds it, the phase plus one (kWireUntracked's for an untracked actor), and its carry in 1/256 tic.
BYTE ComputeWirePhase(bool tracked, uint8_t phase);
BYTE ComputeWireCarry(int carry);

// [Doruk-Aksoy] A told record's phase back, kWireUntracked for an untracked actor or a byte out of range, and its carry in 1/65536 tic.
uint8_t ComputeToldPhase(BYTE subPhase);
int ComputeToldCarry(BYTE subCarry);

// [Doruk-Aksoy] Whether a mirror's carry is off a told one by more than the wire's 1/256 tic keeps, so a mirror that agrees keeps its exact carry.
bool ComputeCarryOffTold(int carry, BYTE subCarry);

// [Doruk-Aksoy] A block of an actor's own per-phase values as they travel, each phase off neutral set and marked where frameSet says a frame set it, none for NULL values.
SnapPhaseValues ComputePhaseValuesOf(const int32_t *values, int32_t neutral, uint32_t frameSet = 0);

// [Doruk-Aksoy] A told block of speeds or minimums back into per-phase values, each told one sanitised and the rest neutral; false where all come out neutral.
bool ComputeSpeedsFromWire(const SnapPhaseValues &told, int32_t out[zx::subtic::PHASE_Count]);
bool ComputeMinTicsFromWire(const SnapPhaseValues &told, int32_t out[zx::subtic::PHASE_Count]);

// [Doruk-Aksoy] The told block as zx::subtic takes it, its values the decoded ones in out.
zx::subtic::TimingTold ComputeToldBlock(const SnapPhaseValues &told, const int32_t out[zx::subtic::PHASE_Count]);

// [Doruk-Aksoy] One held weapon's entry from its own values (NULL for none) and the phases of each a frame set, which naming the blocks it has, 0 for none.
SnapWeaponTiming ComputeWeaponTimingOf(WORD classId, const int32_t *speeds, const int32_t *minTics,
	uint32_t speedsFrame = 0, uint32_t minTicsFrame = 0);

// [Doruk-Aksoy] The order count held weapons are told in: the ready one, then the pending one, then the rest as held, so the one in hand is told first; ready or pending -1 for none.
void ComputeHeldWeaponOrder(int count, int ready, int pending, int order[]);

// [Doruk-Aksoy] The bytes one held weapon's entry takes on the wire.
unsigned int ComputeWeaponTimingBytes(const SnapWeaponTiming &w);

// [Doruk-Aksoy] Adds a held weapon's entry to t where the cap and the room left allow, taking its bytes off room, else marks t as holding more; false where it was left out.
bool ComputeAddHeldWeapon(SnapTiming &t, const SnapWeaponTiming &w, unsigned int &room);

// [Doruk-Aksoy] The timing flags a set's values need: each own block with a phase set, and the weapons where any are told or more are held.
BYTE ComputeTimingFlags(const SnapTiming &t);

// [Doruk-Aksoy] Where classId stands among t's told weapons, -1 for one not told.
int ComputeToldWeapon(const SnapTiming &t, WORD classId);

}} // namespace zx::netsnapshot

#endif
