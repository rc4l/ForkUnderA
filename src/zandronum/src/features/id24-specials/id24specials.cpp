// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/id24-specials/id24specials.h"
#include "features/id24-specials/computation/id24specials_compute.h"
#include "r_defs.h"
#include "p_tags.h"
#include "r_state.h"
#include "r_utility.h"

#include <cstdint>

namespace zx { namespace id24specials {

void ApplyFlatTransform(line_t *line)
{
	const uint32_t lineAngle = R_PointToAngle2 (0, 0, line->dx, line->dy);
	FSectorTagIterator itr (line->args[0]);
	int s;
	while ((s = itr.Next ()) >= 0)
	{
		sector_t *sec = &sectors[s];
		for (int pos = sector_t::floor; pos <= sector_t::ceiling; pos++)
		{
			PlaneLook plane;
			plane.xoffs = sec->GetXOffset (pos).Raw ();
			plane.yoffs = sec->GetYOffset (pos, false).Raw ();
			plane.angle = sec->GetAngle (pos, false);
			const PlaneLook out = ComputeFlatTransform (plane, line->args[2], pos == sector_t::ceiling,
				line->dx.Raw (), line->dy.Raw (), lineAngle);
			sec->SetXOffset (pos, fixed_t::FromRaw (out.xoffs));
			sec->SetYOffset (pos, fixed_t::FromRaw (out.yoffs));
			sec->SetAngle (pos, out.angle);
		}
	}
}

} }
