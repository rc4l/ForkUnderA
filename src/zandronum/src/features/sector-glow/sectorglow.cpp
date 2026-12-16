// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/sector-glow/sectorglow.h"
#include "features/net-replication/mapstate.h"
#include "features/jobs/computation/publishedtable_compute.h"

#include "r_defs.h"
#include "p_tags.h"
#include "r_state.h"

namespace zx { namespace sectorglow {

// [Doruk-Aksoy] Each flat's glow by texture index, as the main thread read it, for the tic derive's lanes.
static zx::jobs::PublishedTable<FlatGlow> g_published;

void ReservePublishedGlows(int textures) { g_published.Reserve(textures); }

void PublishFlatGlow(int texture, const FlatGlow &f)
{
	FlatGlow was;
	if (g_published.Read(texture, was) && ComputeSameFlatGlow(was, f)) return;
	g_published.Publish(texture, f);
}

bool PublishedFlatGlow(int texture, FlatGlow &f) { return g_published.Read(texture, f); }

void ForgetPublishedGlows() { g_published.Clear(); }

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
