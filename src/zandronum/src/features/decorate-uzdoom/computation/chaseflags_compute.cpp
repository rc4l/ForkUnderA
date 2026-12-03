// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "chaseflags_compute.h"

namespace zx { namespace decorateuzdoom {

ChaseRules ComputeChaseRules(int flags)
{
	ChaseRules r;
	r.faceMoveDir = !(flags & kChfNoDirectionTurn);
	r.randomTurn = !(flags & kChfNoRandomTurn);
	r.turnWhenBlocked = !(flags & kChfStopIfBlocked);
	// [Doruk-Aksoy] uzdoom's A_DoChase: STOPIFBLOCKED also keeps the direction after an attack, rolling the move count instead.
	r.postAttackTurn = !(flags & (kChfNoPostAttackTurn | kChfStopIfBlocked));
	r.resetMoveCount = (flags & kChfStopIfBlocked) != 0;
	r.lookAllAround = !(flags & kChfDontLookAllAround);
	r.wanderWhenIdle = (flags & kChfDontIdle) != 0;
	return r;
}

}} // namespace zx::decorateuzdoom
