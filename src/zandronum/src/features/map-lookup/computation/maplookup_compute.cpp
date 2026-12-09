// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/map-lookup/computation/maplookup_compute.h"

namespace zx { namespace maplookup {

MapPresence ComputeMapPresence(bool externalFile, int lumpName, int lumpWad, int lumpMap)
{
	if (externalFile) return MapPresence::Open;
	if (lumpName != -1 && lumpName > lumpWad && lumpName > lumpMap) return MapPresence::Open;
	return (lumpWad != -1 || lumpMap != -1) ? MapPresence::Present : MapPresence::Absent;
}

int ComputeMapFileLump(int lumpWad, int lumpMap)
{
	return lumpMap > lumpWad ? lumpMap : lumpWad;
}

}} // namespace zx::maplookup
