// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] fua_tids: which TIDs are in use on this machine and by what, for a mod moving off TIDs.

#include <climits>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include "actor.h"
#include "c_console.h"
#include "c_dispatch.h"
#include "dthinker.h"
#include "features/actor-refs/computation/tidreport_compute.h"
#include "features/net-snapshot/ghostactor.h"

namespace {

void AddHolder(const AActor *actor, std::vector<zx::actorrefs::TidHolder> &holders)
{
	if (actor->tid != 0 && !(actor->ObjectFlags & OF_EuthanizeMe))
		holders.push_back({ actor->tid, actor->GetClass()->TypeName.GetChars(), actor->Saved().SavedTID == actor->tid });
}

} // namespace

// [Doruk-Aksoy] fua_tids [lo [hi]]: every TID in use, one TID or a span of them.
DIAG_ONLY_CCMD(fua_tids)
{
	const int lo = argv.argc() > 1 ? atoi(argv[1]) : INT_MIN;
	const int hi = argv.argc() > 2 ? atoi(argv[2]) : argv.argc() > 1 ? lo : INT_MAX;
	std::vector<zx::actorrefs::TidHolder> holders;
	TThinkerIterator<AActor> it;
	while (const AActor *actor = it.Next())
		AddHolder(actor, holders);
	// [Doruk-Aksoy] A client's mirrors standing in for actors, which no thinker walk reaches.
	unsigned int snapId = 0;
	for (unsigned int k = 0; k < zx::netsnapshot::MirrorCount(); ++k)
		if (const AActor *mirror = zx::netsnapshot::StandingMirrorAt(k, snapId))
			AddHolder(mirror, holders);
	for (const std::string &line : zx::actorrefs::ComputeTidReport(std::move(holders), lo, hi))
		Printf("%s\n", line.c_str());
}
