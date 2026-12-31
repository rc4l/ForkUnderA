// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/player-leaving/computation/playerleaving_compute.h"

namespace zx { namespace playerleaving {

bool ComputeLeavesGame(bool spectating, bool deadSpectator)
{
	return !spectating || deadSpectator;
}

bool ComputeRunsEvent(bool client, bool leavesGame, bool hasBody)
{
	return !client && leavesGame && hasBody;
}

}} // namespace zx::playerleaving
