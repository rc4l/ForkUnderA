// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// Description: Which legacy commands still go for an actor below level 3: its animation, until a
// snapshot has carried it, since a client holds the copy its legacy spawn made and no mirror yet.
// Pure: capture.cpp asks it for the commands sv_commands.cpp gates by animation.
//

#ifndef __SNAP_LEGACY_COMPUTE_H__
#define __SNAP_LEGACY_COMPUTE_H__

namespace zx { namespace netsnapshot {

// [Doruk-Aksoy] Whether a suppressed animation command goes anyway: its spawn went legacy and no capture has carried it yet, as ZDoom Wars' drops that jump to Stop in their first tic.
bool ComputeAnimGoesBeforeCarry(bool spawnWentLegacy, bool carried);

// [Doruk-Aksoy] Whether a client's mirror counts toward the map's monster and item totals: only where no legacy copy exists to count instead (level 3).
bool ComputeMirrorCountsTotals(int legacyLevel, int existenceLevel);

}} // namespace zx::netsnapshot

#endif // __SNAP_LEGACY_COMPUTE_H__
