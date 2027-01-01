// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] A 3D floor's kind and flags as Sector_Set3DFloor takes them, made into what the engine keeps.

#ifndef ZX_FLOORKIND_COMPUTE_H
#define ZX_FLOORKIND_COMPUTE_H

namespace zx { namespace leveledit {

// [Doruk-Aksoy] The engine's flags (ffloortype_e) and an opacity from 0 to 255.
struct FloorKind
{
	int flags, alpha;
};

// [Doruk-Aksoy] Whether a script may ask for the kind: solid, swimmable or neither, with what turns its insides, seeing or shooting through round.
bool ComputeFloorKindKnown(int kind);

// [Doruk-Aksoy] What Sector_Set3DFloor's second and third arguments and an opacity make of a 3D floor.
FloorKind ComputeFloorKind(int kind, int flags, int alpha);

}} // namespace zx::leveledit

#endif
