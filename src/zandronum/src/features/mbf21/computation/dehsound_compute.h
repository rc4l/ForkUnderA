// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] How a DeHackEd sound number resolves, as UZDoom's DehFindSound does: the patch table's sound, or in a DSDHacked patch a placeholder a later [SOUNDS] line gives its lump.

#ifndef ZX_DEHSOUND_COMPUTE_H
#define ZX_DEHSOUND_COMPUTE_H

#include <string>

namespace zx { namespace mbf21 {

// [Doruk-Aksoy] Where a 0-based sound index leads: nowhere, the table's sound, or a placeholder sound of its own.
enum DehSoundSlot
{
	kDehSoundNone,
	kDehSoundMapped,
	kDehSoundTentative,
};

// [Doruk-Aksoy] The slot for `index`, where `mappedId` is the table's sound for it (0 for none or past the table); mustExist refuses a placeholder, as the scratch's hit sound does.
DehSoundSlot ComputeDehSoundSlot(int index, unsigned tableSize, int mappedId, bool dsdhacked, bool mustExist);

// [Doruk-Aksoy] A placeholder sound's name, UZDoom's "~dsdhacked/#N" for the 0-based index.
std::string ComputeDehTentativeSoundName(int index);

}} // namespace zx::mbf21

#endif
