// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] What a player who arrived by a link does on landing, since the link skipped the menus they would have joined from.
#ifndef ZX_JOINLINK_COMPUTE_H
#define ZX_JOINLINK_COMPUTE_H

namespace zx
{

// [rc4l] Whether a join that just landed asks to play: a link's does, unless the server already put the player in the game.
bool ComputeAsksToPlay(bool fromLink, bool spectating);

} // namespace zx

#endif // ZX_JOINLINK_COMPUTE_H
