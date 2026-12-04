// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Mugshot changes from ACS and DECORATE, each reaching only the players UZDoom's would, on a server by its command.

#ifndef ZX_DECORATEUZDOOM_MUGSHOT_H
#define ZX_DECORATEUZDOOM_MUGSHOT_H

class AActor;

namespace zx { namespace decorateuzdoom {

// [Doruk-Aksoy] Sets the mugshot state for each player viewing from viewer, or for everyone when needsLocalView is false.
void SetMugShotState(AActor *viewer, const char *name, bool needsLocalView);

// [Doruk-Aksoy] Sets this machine's own mugshot state, as a server's command or a local call asks.
void SetLocalMugShotState(const char *name);

// [Doruk-Aksoy] The state this machine's mugshot was last set to, "" before any, which the bridge reports.
const char *LastLocalMugShotState();

}} // namespace zx::decorateuzdoom

#endif // ZX_DECORATEUZDOOM_MUGSHOT_H
