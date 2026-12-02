// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/autocompat/computation/autocompat_compute.h"

namespace zx { namespace autocompat {

bool ComputeMissileShouldClip(bool compatMissileClip, bool autocompat, bool doomOrChexGame, bool doomFormatMap)
{
	return compatMissileClip || (autocompat && doomOrChexGame && doomFormatMap);
}

bool ComputeTransfersSecret(bool compatTransferSecret, bool autocompat, bool doomGame)
{
	return (compatTransferSecret || autocompat) && doomGame;
}

int ComputeTransferredSpecial(int target, int model, int secretMask, bool transferSecret)
{
	const int secret = (target & secretMask) | (transferSecret ? (model & secretMask) : 0);
	return secret | (model & ~secretMask);
}

bool ComputeMikoportalWraps(int64_t z, bool emulateMikoportals)
{
	return emulateMikoportals && z < kZUnderflow;
}

}} // namespace zx::autocompat
