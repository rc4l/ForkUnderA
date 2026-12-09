// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] ID24's floor and ceiling texture transforms (line specials 2048-2056), set once as the map loads.

#ifndef ZX_ID24SPECIALS_COMPUTE_H
#define ZX_ID24SPECIALS_COMPUTE_H

#include <cstdint>

namespace zx { namespace id24specials {

// [Doruk-Aksoy] Static_Init's argument 2 for ID24's transforms, one bit for each part the xlat entry names.
enum FlatTransform
{
	kOffsetFloor = 1,
	kOffsetCeiling = 2,
	kRotateFloor = 4,
	kRotateCeiling = 8,
};

// [Doruk-Aksoy] The wall scrollers' extra argument (xlat's SCROLL_BOTHSIDES) that scrolls the back side too, past a byte so no Hexen-format map sets it.
const int kScrollBothSides = 2048;

// [Doruk-Aksoy] Whether a wall scroller with this extra argument also scrolls a line's back side.
bool ComputeScrollsBackSide(int arg, bool hasBackSide);

// [Doruk-Aksoy] A plane's texture offsets as raw fixed point and its rotation as a BAM angle.
struct PlaneLook
{
	int64_t xoffs = 0, yoffs = 0;
	uint32_t angle = 0;
};

// [Doruk-Aksoy] The plane after the transform `flags` names for it: offset by the line's direction (x against it, y along it, as Boom's scrollers), then turned by the line's angle.
PlaneLook ComputeFlatTransform(const PlaneLook &plane, int flags, bool ceiling, int64_t lineDx, int64_t lineDy, uint32_t lineAngle);

} }

#endif
