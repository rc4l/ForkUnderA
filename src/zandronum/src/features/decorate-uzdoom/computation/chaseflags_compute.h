// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_CHASEFLAGS_COMPUTE_H
#define ZX_CHASEFLAGS_COMPUTE_H

namespace zx { namespace decorateuzdoom {

// [Doruk-Aksoy] The CHF_ flags A_Chase and A_Wander take, as UZDoom's constants.zs numbers them.
enum ChaseFlagBits
{
	kChfFastChase = 1,
	kChfNoPlayActive = 2,
	kChfNightmareFast = 4,
	kChfResurrect = 8,
	kChfDontMove = 16,
	kChfNoRandomTurn = 32,
	kChfNoDirectionTurn = 64,
	kChfNoPostAttackTurn = 128,
	kChfStopIfBlocked = 256,
	kChfDontIdle = 512,
	kChfDontLookAllAround = 1024,
};

// [Doruk-Aksoy] What UZDoom's A_DoChase and A_Wander do or leave out for a set of CHF_ flags.
struct ChaseRules
{
	bool faceMoveDir;		// turn toward the walking direction
	bool randomTurn;		// pick a new direction when the move count runs out
	bool turnWhenBlocked;	// pick a new direction when a step fails
	bool postAttackTurn;	// pick a new direction after an attack
	bool resetMoveCount;	// give the move count a fresh roll after an attack instead
	bool lookAllAround;		// look behind as well when seeking a target
	bool wanderWhenIdle;	// wander rather than go idle with no target (friendly monsters always do)
};

ChaseRules ComputeChaseRules(int flags);

}} // namespace zx::decorateuzdoom

#endif
