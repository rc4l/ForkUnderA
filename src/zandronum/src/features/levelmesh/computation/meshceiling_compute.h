// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] How many vertices the level mesh may hold: whatever the level bakes up to a hard limit, then room to grow by that much again, so a leak is stopped and a big level is not cut short.

#ifndef ZX_LEVELMESH_MESHCEILING_COMPUTE_H
#define ZX_LEVELMESH_MESHCEILING_COMPUTE_H

namespace zx { namespace levelmesh {

// [Doruk-Aksoy] The most any level's mesh holds: 1 GB of vertices, fourteen times what Ar Luminae bakes (3.5 million).
const unsigned kMeshVertexLimit = 50000000u;
// [Doruk-Aksoy] The least a baked level's ceiling is, room for a small level whose walls keep changing shape.
const unsigned kMeshVertexFloor = 2000000u;

// [Doruk-Aksoy] The ceiling once a level's bake left `baked` vertices in the mesh.
unsigned ComputeMeshVertexCeiling(unsigned baked);

// [Doruk-Aksoy] Whether `count` more vertices fit a mesh holding `used` under `ceiling`.
bool ComputeMeshHasRoom(unsigned used, unsigned count, unsigned ceiling);

}} // namespace zx::levelmesh

#endif // ZX_LEVELMESH_MESHCEILING_COMPUTE_H
