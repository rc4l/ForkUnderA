// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/mapinfo-per-level-finale/computation/exittext_compute.h"

namespace zx { namespace finale {

int ComputeExitTextKeys(bool ending, bool secretExitUsed, bool normalExitUsed, ExitKey keys[2])
{
	if (ending)
	{
		keys[0] = secretExitUsed ? ExitKey::Secret : ExitKey::Normal;
		return 1;
	}
	int count = 0;
	if (secretExitUsed) keys[count++] = ExitKey::Secret;
	else if (normalExitUsed) keys[count++] = ExitKey::Normal;
	keys[count++] = ExitKey::NextMap;
	return count;
}

FinaleSource ComputeFinaleSource(const FinaleFacts &facts)
{
	if (facts.ending)
	{
		if (facts.mapEntryFound && facts.mapEntryHasText) return FinaleSource::MapText;
		return facts.noClusterText ? FinaleSource::None : FinaleSource::ClusterExit;
	}
	if (!facts.singlePlayer || facts.suppressed) return FinaleSource::None;
	if (facts.mapEntryFound) return facts.mapEntryHasText ? FinaleSource::MapText : FinaleSource::None;
	if ((facts.sameCluster && !facts.forceClusterText) || facts.noClusterText) return FinaleSource::None;
	if (facts.nextClusterHasEnterText) return FinaleSource::ClusterEnter;
	return facts.thisClusterHasExitText ? FinaleSource::ClusterExit : FinaleSource::None;
}

}} // namespace zx::finale
