// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Doruk-Aksoy
//
// Filename: clientsetup_compute.cpp
//
// Description: The ClientSetup label's walk and who runs it. See
// clientsetup_compute.h.
//
//-----------------------------------------------------------------------------

#include "features/client-setup/computation/clientsetup_compute.h"

zx::clientsetup::SetupWalk zx::clientsetup::ComputeSetupWalk(const SetupFrame *pFrames, int count)
{
	SetupWalk walk = { 0, true };
	if ((pFrames == nullptr) || (count <= 0))
		return walk;
	// [Doruk-Aksoy] A first frame another label shares still runs here, but its actions stay that label's too.
	walk.bOwnsFrames = (pFrames[0].bOtherLabel == false);
	const int max = (count < kMaxFrames) ? count : kMaxFrames;
	for (int i = 0; i < max; ++i)
	{
		if ((i > 0) && pFrames[i].bOtherLabel)
			break;
		walk.frames = i + 1;
		if (pFrames[i].bTimed || pFrames[i].bFlows)
			break;
	}
	return walk;
}

bool zx::clientsetup::ComputeMarksFrame(const SetupWalk &walk, const SetupFrame &frame)
{
	return walk.bOwnsFrames && (frame.bInherited == false);
}

zx::clientsetup::SetupRun zx::clientsetup::ComputeSetupAtFirstTick(bool bServer, bool bClientMode, bool bMirror,
	bool bHasNetId)
{
	if (bServer)
		return kRunNone;
	if (bClientMode == false)
		return kRunAll;
	return (bMirror || bHasNetId) ? kRunNone : kRunAll;
}
