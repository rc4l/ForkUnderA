// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/actorresize/resize.h"
#include "features/actorresize/actorresize.h"

#include "actor.h"
#include "features/net-replication/actorstate.h"

namespace zx { namespace actorresize {

bool ResizeActor(AActor *actor, fixed_t radius, fixed_t height, bool testpos)
{
	const fixed_t oldRadius = actor->radius, oldHeight = actor->height;
	const bool fits = actor->SetSize(radius, height, testpos);
	const ActorResize::SizeDelta delta = ActorResize::ComputeSizeDelta(oldRadius, actor->radius, oldHeight, actor->height);
	if (delta.Any())
		netreplication::SendThingSize(actor, delta.radiusChanged, delta.heightChanged);
	return fits;
}

}} // namespace zx::actorresize
