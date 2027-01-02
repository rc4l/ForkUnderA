// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] A_fua_Chase's walking: at any angle, turning a set amount a tic, by features/smart-chase's maps.
#ifndef ZX_FINECHASE_H
#define ZX_FINECHASE_H

#include <cstdint>

#include "m_fixed.h"

class AActor;
struct FState;

namespace zx { namespace finechase {

struct Gait
{
	uint32_t turn, aim;	// most it turns in a tic walking and lining a shot up, as angle_t, 0 for no limit
	fixed_t speed;		// map units a call, 0 for the monster's own Speed
	fixed_t keep;		// it backs away from a target nearer than this, 0 for never
	bool sways, aims, sidesteps, corners;
};

// [Doruk-Aksoy] One chase call's movement in place of A_Chase's.
void Walk(AActor *actor, const Gait &gait);
// [Doruk-Aksoy] One that may not walk turns after its target.
void Watch(AActor *actor, const Gait &gait);
// [Doruk-Aksoy] It must not go on as it is headed, so it swings well aside for a while.
void TurnAside(AActor *actor);

// [Doruk-Aksoy] It was put somewhere else, so nothing it was headed for holds.
void Moved(AActor *actor);

// [Doruk-Aksoy] Whether it stands lining a missile attack up.
bool Aiming(const AActor *actor);
enum Aim { kFire, kTurning, kLost };
// [Doruk-Aksoy] A missile attack is due: fire now, stand and turn on, or give it up and walk.
Aim TakeAim(AActor *actor, const Gait &gait);

// [Doruk-Aksoy] Once each time it wakes, sends it on to a random later frame of the walk it starts, so a group does not walk in step; true if it went.
bool StartsElsewhere(AActor *actor, FState *calling, bool staggers);
// [Doruk-Aksoy] After a chase call: one left without a target wakes anew.
void NoteAwake(AActor *actor);
// [Doruk-Aksoy] A level is gone, and with it what its monsters remembered.
void ForgetLevel();

}} // namespace zx::finechase

#endif // ZX_FINECHASE_H
