// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/level-edit/computation/floorkind_compute.h"

#include <algorithm>

#include "p_3dfloorflags.h"

namespace zx { namespace leveledit {

bool ComputeFloorKindKnown(int kind)
{
	return (kind & 3) != 0 && (kind & ~(3 | 4 | 16 | 32)) == 0;
}

FloorKind ComputeFloorKind(int kind, int flags, int alpha)
{
	static const int kKinds[] = { 0, FF_SOLID, FF_SWIMMABLE | FF_BOTHPLANES | FF_ALLSIDES | FF_SHOOTTHROUGH | FF_SEETHROUGH, FF_SHOOTTHROUGH | FF_SEETHROUGH };
	FloorKind made = { kKinds[kind & 3] | FF_EXISTS | FF_RENDERALL, std::min(std::max(alpha, 0), 255) };
	int &f = made.flags;
	if (kind & 4) f |= FF_ALLSIDES | FF_BOTHPLANES;
	if (kind & 16) f ^= FF_SEETHROUGH;
	if (kind & 32) f ^= FF_SHOOTTHROUGH;

	if (flags & 1) f |= FF_NOSHADE;
	if (flags & 2) f |= FF_DOUBLESHADOW;
	if (flags & 4) f |= FF_FOG;
	if (flags & 8) f |= FF_THINFLOOR;
	if (flags & 16) f |= FF_UPPERTEXTURE;
	if (flags & 32) f |= FF_LOWERTEXTURE;
	if (flags & 64) f |= FF_ADDITIVETRANS | FF_TRANSLUCENT;
	// [Doruk-Aksoy] One that floods is never solid, and is seen and shot through.
	if ((flags & 128) && !(f & FF_SOLID)) f |= FF_FLOOD | FF_SEETHROUGH | FF_SHOOTTHROUGH;
	if (flags & 512) f |= FF_FADEWALLS;
	if (made.alpha == 0) f &= ~(FF_RENDERALL | FF_BOTHPLANES | FF_ALLSIDES);
	else if (made.alpha != 255) f |= FF_TRANSLUCENT;
	return made;
}

}} // namespace zx::leveledit
