// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/sector-glow/sectorglow.h"
#include "features/net-replication/mapstate.h"

#include "r_defs.h"
#include "p_tags.h"
#include "r_state.h"

namespace zx { namespace sectorglow {

void SetSectorGlow(int tag, int pos, unsigned color, float height)
{
	FSectorTagIterator it(tag);
	int s;
	while ((s = it.Next()) >= 0)
	{
		sectors[s].planes[pos].GlowColor = color;
		sectors[s].planes[pos].GlowHeight = height;
		sectors[s].fua_dirty++;	// [Doruk-Aksoy] the wall caches re-bake its walls' glow
		zx::netreplication::TouchSector(s);
	}
}

}} // namespace zx::sectorglow
