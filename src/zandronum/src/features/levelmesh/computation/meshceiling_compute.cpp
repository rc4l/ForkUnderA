// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/levelmesh/computation/meshceiling_compute.h"

namespace zx { namespace levelmesh {

unsigned ComputeMeshVertexCeiling(unsigned baked)
{
	if (baked >= kMeshVertexLimit / 2) return kMeshVertexLimit;
	return baked * 2 > kMeshVertexFloor ? baked * 2 : kMeshVertexFloor;
}

bool ComputeMeshHasRoom(unsigned used, unsigned count, unsigned ceiling)
{
	return used <= ceiling && count <= ceiling - used;
}

}} // namespace zx::levelmesh
