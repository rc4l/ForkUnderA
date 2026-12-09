// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/id24-specials/computation/id24specials_compute.h"

namespace zx { namespace id24specials {

bool ComputeScrollsBackSide(int arg, bool hasBackSide)
{
	return arg == kScrollBothSides && hasBackSide;
}

PlaneLook ComputeFlatTransform(const PlaneLook &plane, int flags, bool ceiling, int64_t lineDx, int64_t lineDy, uint32_t lineAngle)
{
	PlaneLook out = plane;
	if (flags & (ceiling ? kOffsetCeiling : kOffsetFloor))
	{
		out.xoffs -= lineDx;
		out.yoffs += lineDy;
	}
	// [Doruk-Aksoy] Turned by the line's angle, the way a texture faces along the line that set it.
	if (flags & (ceiling ? kRotateCeiling : kRotateFloor))
		out.angle -= lineAngle;
	return out;
}

} }
