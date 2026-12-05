// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] UZDoom's SBARINFO tests IfCVarInt, IfWaterLevel and IfInvulnerable, each negatable with `not`.

#ifndef ZX_SBARINFOFLOW_COMPUTE_H
#define ZX_SBARINFOFLOW_COMPUTE_H

namespace zx { namespace sbarinfoflow {

// [Doruk-Aksoy] uzdoom@2ed4208a1b: the cvar's value equal to the value with `equal`, else at least it.
bool ComputeCVarIntTruth(int cvarValue, int value, bool equal);

// [Doruk-Aksoy] uzdoom@1f2c8181bb: the player at least this deep in water.
bool ComputeWaterLevelTruth(int waterlevel, int value);

// [Doruk-Aksoy] uzdoom@42edd7db22: invulnerable by flag or by either god mode.
bool ComputeInvulnerableTruth(bool invulnerableFlag, bool godMode, bool godMode2);

// [Doruk-Aksoy] A test's truth with `not` applied.
bool ComputeNegatedTruth(bool truth, bool negate);

}} // namespace zx::sbarinfoflow

#endif // ZX_SBARINFOFLOW_COMPUTE_H
