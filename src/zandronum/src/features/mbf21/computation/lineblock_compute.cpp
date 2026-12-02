// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/mbf21/computation/lineblock_compute.h"

namespace zx { namespace mbf21 {

bool ComputeLineBlocks(const LineBlockInput &in)
{
	if (in.lineBlocksAll)
		return true;
	if (!in.passesMonsterLines)
	{
		if (in.lineBlocksMonsters)
			return true;
		if (in.lineBlocksLandMonsters && !in.floats)
			return true;
	}
	if (in.blockedAsPlayer && in.lineBlocksPlayers)
		return true;
	return in.floats && in.lineBlocksFloaters;
}

}} // namespace zx::mbf21
