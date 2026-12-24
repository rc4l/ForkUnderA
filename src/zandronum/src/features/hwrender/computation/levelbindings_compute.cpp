// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/hwrender/computation/levelbindings_compute.h"

namespace zx { namespace hwrender {

const char *ComputeLevelBufferName(int buffer)
{
	static const char *const kNames[kLevelBuffers] = { "Pieces", "StackVis", "DynData", "ModelGeo", "SectorLight", "FlatHeights" };
	return buffer >= 0 && buffer < kLevelBuffers ? kNames[buffer] : nullptr;
}

int ComputeStaleLevelBuffers(const void *const *held, const void *const *current, int n)
{
	int stale = 0;
	for (int i = 0; i < n; i++)
		if (current[i] != nullptr && held[i] != current[i]) stale++;
	return stale;
}

unsigned ComputeLevelTableCapacity(int entries)
{
	const unsigned n = entries > 0 ? (unsigned)entries : 0u;
	const unsigned grown = n + n / 4;
	return grown > 1024u ? grown : 1024u;
}

}} // namespace zx::hwrender
