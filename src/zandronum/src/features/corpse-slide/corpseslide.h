// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Corpses sliding off ledges and steps with MBF's pseudotorque, when the server's sv_fua_corpseslide asks.

#ifndef ZX_CORPSESLIDE_H
#define ZX_CORPSESLIDE_H

class AActor;

namespace zx { namespace corpseslide {

// [Doruk-Aksoy] After an actor's movement each tic: a corpse hanging over a lower floor pushed off it, its push sent to every client, and its place once it comes to rest.
void Tick(AActor *actor);

}} // namespace zx::corpseslide

#endif // ZX_CORPSESLIDE_H
