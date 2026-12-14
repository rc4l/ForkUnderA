// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] fua_GetActorMotion (24015): an actor's velocity plus the walking steps a monster takes by position, which its velocity never shows.

#ifndef ZX_ACTORMOTION_H
#define ZX_ACTORMOTION_H

#include "features/actor-motion/computation/actormotion_compute.h"
#include "basictypes.h"
#include <cstdint>

class AActor;
class FBehavior;

namespace zx { namespace actormotion {

// [Doruk-Aksoy] Records the step one P_Move call takes, from where the walker stood as the call began to where it stands as the call ends.
class StepGuard
{
public:
	StepGuard(AActor *actor, int speed);
	~StepGuard();

private:
	AActor *m_actor;
	fixed_t m_x, m_y, m_z;
	int64_t m_speed;
};

// [Doruk-Aksoy] Drops the actor's step, as it is destroyed.
void Forget(AActor *actor);

// [Doruk-Aksoy] The actor's motion in fixed-point units a tic.
void Motion(const AActor *actor, int32_t out[3]);

// [Doruk-Aksoy] fua_GetActorMotion(tid [, channel]): the motion's x, its y and z written to the channel array; 0 and nothing written for no actor.
int CallGetActorMotion(FBehavior *module, const AActor *actor, int channel);

}} // namespace zx::actormotion

#endif
