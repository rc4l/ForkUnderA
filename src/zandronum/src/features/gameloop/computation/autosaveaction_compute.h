// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] What a level-entry autosave leaves as the game's pending action (d_net.cpp DEM_DOAUTOSAVE).

#ifndef ZX_AUTOSAVEACTION_COMPUTE_H
#define ZX_AUTOSAVEACTION_COMPUTE_H

namespace zx { namespace gameloop {

// [Doruk-Aksoy] The action after an autosave arrives: the autosave, unless an action such as a map change is already pending, which keeps its place.
inline int ComputeAutosaveAction(int pending, int nothing, int autosave)
{
	return pending == nothing ? autosave : pending;
}

}} // namespace zx::gameloop

#endif // ZX_AUTOSAVEACTION_COMPUTE_H
