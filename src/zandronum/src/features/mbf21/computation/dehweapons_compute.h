// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] DeHackEd weapon rules: the ammo use a patched weapon's Fire chain implies (uzdoom@25f28c4b5, 1c4d48f5f).

#ifndef ZX_DEHWEAPONS_COMPUTE_H
#define ZX_DEHWEAPONS_COMPUTE_H

namespace zx { namespace mbf21 {

// [Doruk-Aksoy] The first attack a patched weapon's Fire chain reaches: none, MBF21's A_ConsumeAmmo, or a vanilla attack of the ammo table.
enum DehFireKind { kFireNone, kFireConsumeAmmo, kFireAttack };

// [Doruk-Aksoy] The weapon's AmmoUse1: nothing without an attack, the class's own for A_ConsumeAmmo, else the attack's (BFG cells where it says -1).
int ComputeDehAmmoUse(int kind, int classUse, int attackUse, int bfgCells);

}} // namespace zx::mbf21

#endif
