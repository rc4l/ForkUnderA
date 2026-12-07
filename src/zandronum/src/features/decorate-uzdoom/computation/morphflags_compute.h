// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_MORPHFLAGS_COMPUTE_H
#define ZX_MORPHFLAGS_COMPUTE_H

namespace zx { namespace decorateuzdoom {

// [Doruk-Aksoy] The MORPH_ style flags these decisions read (g_shared/a_morph.h), which UZDoom's MRF_ constants match.
enum MorphFlags
{
	kMorphWhenInvulnerable = 0x40,
	kMorphUndoByTomeOfPower = 0x4,
	kMorphUndoByChaosDevice = 0x8,
	kMorphUndoByTimeout = 0x1000,
	kMorphStandardUndoing = kMorphUndoByTomeOfPower | kMorphUndoByChaosDevice | kMorphUndoByTimeout,
	kMorphTransferTranslation = 0x4000,
	kMorphKeepArmor = 0x8000,
	kMorphIgnoreInvuln = 0x10000,
};

// [Doruk-Aksoy] Whether invulnerability refuses a player's morph: not under IGNOREINVULN (uzdoom@3033fafaa7), nor for a player morphing themself under WHENINVULNERABLE.
bool ComputeMorphRefusedByInvuln(bool invulnerable, bool selfActivated, int style);

// [Doruk-Aksoy] Whether invulnerability refuses an unmorph: not when unmorphing with IGNOREINVULN, nor for a player unmorphing themself under WHENINVULNERABLE or a standard undoing.
bool ComputeUnmorphRefusedByInvuln(bool invulnerable, bool selfActivated, int morphStyle, int unmorphFlags);

// [Doruk-Aksoy] uzdoom@6c64a4403c: whether a morph takes the player's armor, which KEEPARMOR stops.
bool ComputeMorphRemovesArmor(int style);

// [Doruk-Aksoy] uzdoom@69a00ddabb: whether the morphed actor takes the original's translation, under TRANSFERTRANSLATION and unless it is DONTTRANSLATE.
bool ComputeMorphTransfersTranslation(int style, bool morphedDontTranslate);

}} // namespace zx::decorateuzdoom

#endif // ZX_MORPHFLAGS_COMPUTE_H
