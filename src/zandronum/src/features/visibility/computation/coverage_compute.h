// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] GLSectorStackPortal::SetupCoverage's node pass: which BSP nodes hold a subsector the portal covers, so a stacked view's walk enters them whatever its clipper says.

#ifndef ZX_COVERAGE_COMPUTE_H
#define ZX_COVERAGE_COMPUTE_H

namespace zx { namespace visibility {

// [rc4l] A node's two children as indices: a node's own, or ~subsector for a leaf.
struct CoverageNode { int child[2]; };

// [Doruk-Aksoy] Mark in nodeCovered, cleared by the caller, every node above one of the `count` covered subsectors, as GL's SetCoverage does, climbing each one's parents (child slot node * 2 + side, -1 at the root) until one is already marked.
void ComputeNodeCoverage(const int *nodeUp, const int *subUp, const int *subs, int count, unsigned char *nodeCovered);

}} // namespace zx::visibility

#endif // ZX_COVERAGE_COMPUTE_H
