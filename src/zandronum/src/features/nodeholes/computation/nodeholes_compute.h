// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] The gaps ZDBSP leaves in a very detailed map's GL nodes: which loops of partnerless minisegs bound one, and the triangles that fill it.
// Provenance: uzdoom@a8e7a7c9c9f6cd372a32ff5cf45ca6b55b24a73d src/maploader/renderinfo.cpp MapLoader::FixMinisegReferences and FixHoles, from gzdoom@49bfdbef9f0643e495c80734762822f429586df5
//   https://github.com/ZDoom/gzdoom/commit/49bfdbef9f0643e495c80734762822f429586df5

#ifndef ZX_NODEHOLES_COMPUTE_H
#define ZX_NODEHOLES_COMPUTE_H

#include <utility>
#include <vector>

namespace zx { namespace nodeholes {

struct HolePoint { double x, y; };

// [Doruk-Aksoy] One miniseg no other seg is the partner of: its ends as vertex numbers and its start's place, its subsector and that subsector's render sector, and whether the subsector draws a flat (three edges or more).
struct LooseMiniseg
{
	int v1, v2;
	HolePoint start;
	int subsector, sector;
	bool drawn;
};

// [Doruk-Aksoy] What the loose minisegs make: pairs that are each other's partners after all, and closed loops around holes, both as places in the list given.
struct NodeGaps
{
	std::vector<std::pair<int, int> > partners;
	std::vector<std::vector<int> > loops;
};
NodeGaps ComputeNodeGaps(const std::vector<LooseMiniseg> &segs);

// [Doruk-Aksoy] A simple polygon as triangles wound clockwise, as a subsector's own edges run, three points each; a polygon of no area gives none.
std::vector<HolePoint> ComputePolygonTriangles(std::vector<HolePoint> ring);

// [Doruk-Aksoy] One hole's triangles for one subsector on its edge, first for the hole's first drawn one, which alone draws a translucent plane so it blends once.
struct HoleFill
{
	int subsector;
	bool first;
	std::vector<HolePoint> triangles;
};
// [Doruk-Aksoy] Every drawn subsector on a hole's edge fills it, since the renderer draws a subsector only where a view's walk reached it.
std::vector<HoleFill> ComputeHoleFills(const std::vector<LooseMiniseg> &segs, const NodeGaps &gaps);

}} // namespace zx::nodeholes

#endif // ZX_NODEHOLES_COMPUTE_H
