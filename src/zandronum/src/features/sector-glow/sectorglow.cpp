// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/sector-glow/sectorglow.h"
#include "features/net-replication/mapstate.h"
#include "features/jobs/computation/publishedtable_compute.h"

#include "r_defs.h"
#include "p_tags.h"
#include "r_state.h"

namespace zx { namespace sectorglow {

// [Doruk-Aksoy] Each flat's glow by texture index, as the main thread read it, for the tic derive's lanes; never destroyed, since the texture manager's destructor forgets it at exit.
static zx::jobs::PublishedTable<FlatGlow> &Published()
{
	static zx::jobs::PublishedTable<FlatGlow> *const table = new zx::jobs::PublishedTable<FlatGlow>;
	return *table;
}

void ReservePublishedGlows(int textures) { Published().Reserve(textures); }

void PublishFlatGlow(int texture, const FlatGlow &f)
{
	FlatGlow was;
	if (Published().Read(texture, was) && ComputeSameFlatGlow(was, f)) return;
	Published().Publish(texture, f);
}

bool PublishedFlatGlow(int texture, FlatGlow &f) { return Published().Read(texture, f); }

void ForgetPublishedGlows() { Published().Clear(); }

void SetSectorGlow(int tag, int pos, unsigned color, float height)
{
	FSectorTagIterator it(tag);
	int s;
	while ((s = it.Next()) >= 0)
	{
		sectors[s].planes[pos].GlowColor = color;
		sectors[s].planes[pos].GlowHeight = height;
		sectors[s].NoteChanged();	// [Doruk-Aksoy] features/gamecopy
		sectors[s].fua_dirty++;	// [Doruk-Aksoy] the wall caches re-bake its walls' glow
		zx::netreplication::TouchSector(s);
	}
}

}} // namespace zx::sectorglow
