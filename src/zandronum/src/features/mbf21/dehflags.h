// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] uzdoom@9082ef7d's actorinlines: MBF's bounce factors and jumping read from an actor's current flags.

#ifndef ZX_MBF21_DEHFLAGS_H
#define ZX_MBF21_DEHFLAGS_H

#include "actor.h"
#include "features/mbf21/computation/dehflags_compute.h"

namespace zx { namespace mbf21 {

// [Doruk-Aksoy] A floor or ceiling bounce's factor: MBF's for a DeHackEd bounce, which follows the flags MBF reads, else the actor's own.
inline fixed_t GetMBFBounceFactor (const AActor *actor)
{
	return fixed_t::FromRaw (ComputeMbfBounceFactor (!!(actor->BounceFlags & BOUNCE_DEH), !!(actor->flags & MF_NOGRAVITY), !!(actor->flags & MF_FLOAT),
		!!(actor->flags & MF_DROPOFF), actor->Cls().bouncefactor.Raw ()));
}

// [Doruk-Aksoy] A wall or actor bounce's factor: MBF's for a DeHackEd bounce, else the actor's own.
inline fixed_t GetWallBounceFactor (const AActor *actor)
{
	return fixed_t::FromRaw (ComputeWallBounceFactor (!!(actor->BounceFlags & BOUNCE_DEH), !!(actor->flags & MF_NOGRAVITY), actor->Cls().wallbouncefactor.Raw ()));
}

// [Doruk-Aksoy] Whether a walker may rise to a ledge: CANJUMP, or an MBF bouncer that thinks and floats.
inline bool CanJump (const AActor *actor)
{
	return ComputeCanJump (!!(actor->flags6 & MF6_CANJUMP), !!(actor->BounceFlags & BOUNCE_MBF), actor->IsSentient (), !!(actor->flags & MF_FLOAT));
}

}} // namespace zx::mbf21

#endif
