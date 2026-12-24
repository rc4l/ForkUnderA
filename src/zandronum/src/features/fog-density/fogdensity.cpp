// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/fog-density/fogdensity.h"
#include "features/net-replication/mapstate.h"

#include "r_defs.h"
#include "p_tags.h"
#include "r_state.h"

namespace zx { namespace fogdensity {

void SetFogDensity(int tag, int density)
{
	FSectorTagIterator it(tag);
	int s;
	while ((s = it.Next()) >= 0)
	{
		sectors[s].FogDensity = density;
		sectors[s].NoteChanged();	// [Doruk-Aksoy] features/gamecopy
		zx::netreplication::TouchSector(s);
	}
}

}} // namespace zx::fogdensity
