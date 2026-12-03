// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] DeHackEd thing fields MBF21 added: the "Blood color" table (uzdoom@dfd51ec6d).

#ifndef ZX_DEHTHING_COMPUTE_H
#define ZX_DEHTHING_COMPUTE_H

#include <cstdint>

namespace zx { namespace mbf21 {

// [Doruk-Aksoy] uzdoom@26a377c00: a patch value read as signed 64-bit, so "-1" is -1 everywhere; false when it lies outside every signed and unsigned int.
bool ComputeDehNumber(const char *text, int64_t &value, char **end);

// [Doruk-Aksoy] A "Blood color" number's colour as 0xAARRGGBB: 0 for 0 (Doom's red) or any number past the table's nine.
unsigned ComputeDehBloodColor(long value);

// [Doruk-Aksoy] uzdoom@3f05f38a6: a health bonus's cap, whose -1 a [MISC] patch leaves for run time: DeHackEd's max health, doubled unless compat_dehhealth.
int ComputeHealthBonusMax(int maxAmount, int dehMaxHealth, bool dehHealthCompat);

// [Doruk-Aksoy] uzdoom@7b30f9350: whether the automap draws an inventory item as a key, a DeHackEd pickup counting by the key it replaces.
bool ComputeAutomapDrawsKey(bool isKey, bool isDehackedPickup, bool replaceeIsKey);

}} // namespace zx::mbf21

#endif
