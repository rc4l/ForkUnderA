// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/actor-motion/actormotion.h"

#include "actor.h"
#include "g_level.h"
#include "info.h"
#include "tarray.h"
#include "features/acsvec/acsvec.h"

namespace zx { namespace actormotion {

namespace {

// [Doruk-Aksoy] The last step of each walker that has moved, unsaved: after a load a walker reads its velocity until it steps again.
TMap<const AActor *, MotionStep> g_steps;

} // namespace

StepGuard::StepGuard(AActor *actor, int speed)
	: m_actor(actor), m_x(actor->x), m_y(actor->y), m_z(actor->z), m_speed(speed)
{
}

StepGuard::~StepGuard()
{
	const int64_t d[3] = { (m_actor->x - m_x).Raw(), (m_actor->y - m_y).Raw(), (m_actor->z - m_z).Raw() };
	if (!ComputeStepIsWalk(d[0], d[1], m_speed))
	{
		Forget(m_actor);
		return;
	}
	MotionStep *step = g_steps.CheckKey(m_actor);
	if (step == NULL)
	{
		if (d[0] == 0 && d[1] == 0 && d[2] == 0)
			return;
		step = &g_steps[m_actor];
	}
	ComputeRecordStep(*step, level.maptime, d, m_actor->state != NULL ? m_actor->state->GetTics() : 1);
}

void Forget(AActor *actor)
{
	g_steps.Remove(actor);
}

void Motion(const AActor *actor, int32_t out[3])
{
	const int64_t vel[3] = { actor->velx.Raw(), actor->vely.Raw(), actor->velz.Raw() };
	const MotionStep *step = g_steps.CheckKey(actor);
	ComputeMotion(step != NULL ? *step : MotionStep(), level.maptime, vel, out);
}

int CallGetActorMotion(FBehavior *module, const AActor *actor, int channel)
{
	if (actor == NULL)
		return 0;
	int32_t motion[3];
	Motion(actor, motion);
	zx::acsvec::WriteChannel(module, channel, motion + 1, 2);
	return motion[0];
}

}} // namespace zx::actormotion
