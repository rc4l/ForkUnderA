// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] DeHackEd frames by number, for those no class owns (DSDHacked's past the DEHEXTRA pool): how a save records one, and UZDoom's P_SetSafeFlash choice.

#ifndef ZX_DEHFRAMES_COMPUTE_H
#define ZX_DEHFRAMES_COMPUTE_H

namespace zx { namespace mbf21 {

// [Doruk-Aksoy] A save records an unowned frame as AActor with this count plus its DeHackEd number, far past AActor's own states and its null marker (127).
enum { kDehFrameSaveBase = 1 << 20 };

// [Doruk-Aksoy] The count a save writes for DeHackEd frame `frame`.
unsigned ComputeDehFrameSaveCount(int frame);

// [Doruk-Aksoy] The DeHackEd frame an AActor count names, or false for one of AActor's own states or the null marker.
bool ComputeDehFrameFromSaveCount(unsigned count, int *frame);

// [Doruk-Aksoy] Which flash P_SetSafeFlash sets: the wanted one (flash + index), the base flash, or the DeHackEd frame `index` past the flash's number.
enum SafeFlashPick
{
	kFlashWanted,
	kFlashBase,
	kFlashDehNumbered,
};

// [Doruk-Aksoy] UZDoom's rule: a weapon class owning the flash sets the wanted frame when it owns that too, the base one when the flash has no DeHackEd number; otherwise the numbered frame where it exists, else the base.
SafeFlashPick ComputeSafeFlashPick(bool classOwnsFlash, bool classOwnsWanted, bool flashNumbered, bool numberedWantedExists);

}} // namespace zx::mbf21

#endif
