// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/skirmish-levels/computation/skirmishlevels_compute.h"

namespace zx { namespace skirmishlevels {

MapPresence ComputeMapPresence(bool externalFile, int lumpName, int lumpWad, int lumpMap)
{
	if (externalFile) return MapPresence::Open;
	if (lumpName != -1 && lumpName > lumpWad && lumpName > lumpMap) return MapPresence::Open;
	return (lumpWad != -1 || lumpMap != -1) ? MapPresence::Present : MapPresence::Absent;
}

}} // namespace zx::skirmishlevels
