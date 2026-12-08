// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_CLIENTSIDE_COMPUTE_H
#define ZX_CLIENTSIDE_COMPUTE_H

namespace zx { namespace decorateuzdoom {

// [Doruk-Aksoy] uzdoom@f7e62a8cd6: whether a new actor is left out of saves, a client-side class's always being.
bool ComputeSpawnIsTransient(bool classTransient, bool classClientSide);

// [Doruk-Aksoy] Whether a finished class is CLIENTSIDEONLY: +CLIENTSIDE makes it one, and -CLIENTSIDE under a client-side parent takes the parent's away.
bool ComputeClassClientSideOnly(bool clientSide, bool parentClientSide, bool clientSideOnly);

// [Doruk-Aksoy] uzdoom@1c3d7f4e99: whether one class may replace another, which it may only when both or neither are client-side.
bool ComputeReplacementAllowed(bool replaceeClientSide, bool replacementClientSide);

// [Doruk-Aksoy] Whether an actor is on a caller's side of the world, a world caller seeing only world actors and a client-side one only client-side ones.
bool ComputeOnCallersSide(bool actorClientSide, bool callerClientSide);

// [Doruk-Aksoy] uzdoom@67dde86d40: whether a thing hitting water spawns a splash class, a client-side thing spawning only client-side ones.
bool ComputeSplashSpawns(bool thingClientSide, bool splashClientSide);

}} // namespace zx::decorateuzdoom

#endif // ZX_CLIENTSIDE_COMPUTE_H
