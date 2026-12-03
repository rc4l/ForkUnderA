// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/mbf21/computation/dehframes_compute.h"

namespace zx { namespace mbf21 {

unsigned ComputeDehFrameSaveCount(int frame)
{
	return (unsigned)kDehFrameSaveBase + (unsigned)frame;
}

bool ComputeDehFrameFromSaveCount(unsigned count, int *frame)
{
	if (count < (unsigned)kDehFrameSaveBase)
		return false;
	*frame = (int)(count - (unsigned)kDehFrameSaveBase);
	return true;
}

SafeFlashPick ComputeSafeFlashPick(bool classOwnsFlash, bool classOwnsWanted, bool flashNumbered, bool numberedWantedExists)
{
	if (classOwnsFlash && classOwnsWanted)
		return kFlashWanted;
	if (classOwnsFlash && !flashNumbered)
		return kFlashBase;
	return (flashNumbered && numberedWantedExists) ? kFlashDehNumbered : kFlashBase;
}

FrameWire ComputeFrameWire(bool ownerFound, bool actorDescendsFromOwner, bool dehNumbered)
{
	if (ownerFound && actorDescendsFromOwner)
		return kFrameWireClassOffset;
	if (dehNumbered)
		return kFrameWireDehNumber;
	return ownerFound ? kFrameWireClassOffset : kFrameWireNone;
}

}} // namespace zx::mbf21
