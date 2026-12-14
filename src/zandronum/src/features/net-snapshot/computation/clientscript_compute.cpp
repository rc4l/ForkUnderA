// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/net-snapshot/computation/clientscript_compute.h"

namespace zx { namespace netsnapshot {

int ComputeCosScriptCall(bool bHasMap, bool bMapIsZero, bool bNameConstant, bool bClientSide)
{
	if (bHasMap && (bMapIsZero == false))
		return SNAPSCRIPT_OTHERMAP;
	if (bNameConstant == false)
		return SNAPSCRIPT_COMPUTED;
	return bClientSide ? SNAPSCRIPT_OK : SNAPSCRIPT_SERVER;
}

SnapEntryRun ComputeMirrorEntryRun(const SnapEntryFacts &facts, int window)
{
	SnapEntryRun run = { false, -1 };
	if (facts.bLands == false)
		return run;
	if ((facts.stateTics < 0) || (facts.ticsLeft == 255))
	{
		run.bRuns = (facts.bSeen == false);
		return run;
	}
	const int elapsed = (facts.stateTics > facts.ticsLeft) ? (facts.stateTics - facts.ticsLeft) : 0;
	if (elapsed + facts.ageTics > window)
		return run;
	run.entryTic = facts.nowTic - facts.ageTics - elapsed;
	const int apart = run.entryTic - facts.lastEntryTic;
	run.bRuns = (facts.bSeen == false) || (facts.lastEntryTic < 0) || (apart > 1) || (apart < -1);
	return run;
}

}} // namespace zx::netsnapshot
