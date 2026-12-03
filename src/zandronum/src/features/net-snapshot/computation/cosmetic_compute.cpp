// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

#include "cosmetic_compute.h"

namespace zx { namespace netsnapshot {

int ComputeCosRow(bool bInert, bool bClientSide, bool bNoNetID, bool bAcsNamed)
{
	// [Kaori-Chani] An ACS-named class keeps its server copy: lookups by class name run on it.
	if (bClientSide)
		return (bInert && (bAcsNamed == false)) ? SNAPCOS_ROW_GONE : SNAPCOS_ROW_KEPT;
	if (bNoNetID)
		return bInert ? SNAPCOS_ROW_INERT : SNAPCOS_ROW_PLAIN;
	return SNAPCOS_ROW_NONE;
}

bool ComputeCosClientMakes(bool bFixedAction, bool bSpawnerNetworked)
{
	return bFixedAction && bSpawnerNetworked;
}

}} // namespace zx::netsnapshot
