// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/acs-position/acsposition.h"
#include "features/acs-position/computation/acsposition_compute.h"

#include "actor.h"
#include "d_player.h"
#include "p_local.h"
#include "r_utility.h"
#include "features/actorresize/actorresize.h"
#include "features/actorresize/resize.h"
#include "features/net-replication/actorstate.h"
#include "features/own-eye/owneye.h"
#include "features/smooth-steps/smoothsteps.h"

namespace zx { namespace acsposition {

int SetActorOrigin(AActor *actor, int32_t x, int32_t y, int32_t z, int flags)
{
	const OriginPlan plan = ComputeOriginPlan(flags);
	if (actor == NULL)
		return ComputeOriginResult(false, plan.testFit, false);
	actor->SetOrigin(fixed_t::FromRaw(x), fixed_t::FromRaw(y), fixed_t::FromRaw(z));
	zx::owneye::Placed(actor);
	const bool fits = !plan.testFit || P_TestMobjLocation(actor);
	if (plan.snap)
	{
		actor->PrevX = actor->x;
		actor->PrevY = actor->y;
		actor->PrevZ = actor->z;
		zx::smoothsteps::Forget(actor);
		// [Doruk-Aksoy] The view follows its camera without the slide too; from a tic on its own thread the reset waits for the handoff.
		if (actor == players[consoleplayer].camera)
			R_ResetViewInterpolation();
	}
	// [Doruk-Aksoy] On a client only a clientside script runs, and its move stays on its machine.
	netreplication::SendThingOrigin(actor);
	return ComputeOriginResult(true, plan.testFit, fits);
}

int SetActorSize(AActor *actor, int32_t radius, int32_t height, bool testpos)
{
	if (actor == NULL)
		return 0;
	const fixed_t r = ActorResize::ComputeResolvedDimension(fixed_t::FromRaw(radius), actor->radius);
	const fixed_t h = ActorResize::ComputeResolvedDimension(fixed_t::FromRaw(height), actor->height);
	return actorresize::ResizeActor(actor, r, h, testpos) ? 1 : 0;
}

}} // namespace zx::acsposition
