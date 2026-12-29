// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] A_fua_Chase's walking: at any angle, turning a set amount a tic, by features/smart-chase's maps.
#ifndef ZX_FINECHASE_H
#define ZX_FINECHASE_H

#include <cstdint>

class AActor;

namespace zx { namespace finechase {

struct Gait
{
	uint32_t turn;	// most it turns in a tic, as an angle_t
	bool sways;
};

// [Doruk-Aksoy] One chase call's movement in place of A_Chase's.
void Walk(AActor *actor, const Gait &gait);
// [Doruk-Aksoy] It must not go on as it is headed, so it swings well aside for a while.
void TurnAside(AActor *actor);

}} // namespace zx::finechase

#endif // ZX_FINECHASE_H
