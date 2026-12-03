// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/mbf21/computation/dehsound_compute.h"

namespace zx { namespace mbf21 {

DehSoundSlot ComputeDehSoundSlot(int index, unsigned tableSize, int mappedId, bool dsdhacked, bool mustExist)
{
	if (index < 0)
		return kDehSoundNone;
	if ((unsigned)index < tableSize && mappedId != 0)
		return kDehSoundMapped;
	return (dsdhacked && !mustExist) ? kDehSoundTentative : kDehSoundNone;
}

std::string ComputeDehTentativeSoundName(int index)
{
	return "~dsdhacked/#" + std::to_string(index);
}

}} // namespace zx::mbf21
