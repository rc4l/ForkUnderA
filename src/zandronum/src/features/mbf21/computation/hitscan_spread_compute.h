// [rc4l] MBF21 hitscan-spread math for the parameterized bullet attacks (A_MonsterBulletAttack,
// A_WeaponBulletAttack). Pure so the triangular distribution and the int64 scaling that avoids
// overflow are unit-testable off-engine. The engine supplies the two RNG rolls (kept in the engine so
// demos/netcode stay deterministic) and the spread as a BAM angle; this file does the arithmetic.
// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
#ifndef ZX_MBF21_HITSCAN_SPREAD_COMPUTE_H
#define ZX_MBF21_HITSCAN_SPREAD_COMPUTE_H

#include <cstdint>

namespace zx { namespace mbf21 {

// Triangular hitscan spread. `spreadBam` is the max spread as a BAM angle; `rnd1`/`rnd2` are two
// independent 0..255 engine randoms. Returns the signed BAM angle offset: spreadBam * (rnd1 - rnd2) / 255.
// [Doruk-Aksoy] A negative spread keeps its sign, as UZDoom's MBF21 attacks do, where DSDA took its absolute value.
// int64 intermediate avoids the overflow of a 2^32-scale BAM times +/-255.
int ComputeHitscanAngleBAM(int64_t spreadBam, int rnd1, int rnd2);

}} // namespace zx::mbf21

#endif // ZX_MBF21_HITSCAN_SPREAD_COMPUTE_H
