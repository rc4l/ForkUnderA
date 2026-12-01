// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

#include "shot_compute.h"

namespace zx { namespace netsnapshot {

bool ComputeShotPuffCandidate(const SnapShotPuff* puffs, unsigned int count, unsigned int classId,
	int tic)
{
	for (unsigned int i = 0; i < count; ++i)
	{
		const SnapShotPuff& p = puffs[i];
		if ((p.classId == classId) && (p.tic <= tic) && (tic - p.tic <= kSnapShotWindowTics))
			return true;
	}
	return false;
}

int ComputeShotPuffPair(const SnapShotPuff* puffs, unsigned int count, unsigned int classId,
	double x, double y, double z, int tic)
{
	int best = -1;
	for (unsigned int i = 0; i < count; ++i)
	{
		const SnapShotPuff& p = puffs[i];
		if (p.paired || (p.classId != classId) || (p.tic > tic)
			|| (tic - p.tic > kSnapShotWindowTics))
			continue;
		const double dx = p.x - x, dy = p.y - y, dz = p.z - z;
		if ((dx * dx + dy * dy > kSnapShotAcross * kSnapShotAcross) || (dz > kSnapShotUpDown)
			|| (-dz > kSnapShotUpDown))
			continue;
		if ((best < 0) || (p.tic < puffs[best].tic))
			best = (int)i;
	}
	return best;
}

}} // namespace zx::netsnapshot
