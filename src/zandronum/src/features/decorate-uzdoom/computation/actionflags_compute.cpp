// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-uzdoom/computation/actionflags_compute.h"

namespace zx { namespace decorateuzdoom {

int ComputeSawLineAttackFlags(int sawFlags)
{
	return (sawFlags & kSfNoRandomPuffZ) ? kLafNoRandomPuffZ : 0;
}

bool ComputeTeleportRefused(bool noTeleport, int tfFlags)
{
	return noTeleport && !(tfFlags & kTfOverride);
}

bool ComputeTeleportMisfits(int tfFlags, int64_t spotZ, int64_t spotFloorZ, int64_t spotCeilingZ, int64_t height)
{
	if (!(tfFlags & kTfSensitiveZ))
		return false;
	const int64_t posZ = (tfFlags & kTfUseSpotZ) ? spotZ : spotFloorZ;
	return posZ + height > spotCeilingZ || posZ < spotFloorZ;
}

bool ComputeTeleportJumps(int tfFlags, bool hasState)
{
	return !(tfFlags & kTfNoJump) && hasState;
}

bool ComputeTeleportSendsMove(bool movedCaller, bool jumps)
{
	return !movedCaller || !jumps;
}

bool ComputeBlastNeedsSight(int blastFlags)
{
	return (blastFlags & kBfOnlyVisibleThings) != 0;
}

}} // namespace zx::decorateuzdoom
