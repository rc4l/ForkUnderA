// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/nodeholes/nodeholes.h"

#include <unordered_map>
#include <utility>
#include <vector>

#include "doomtype.h"
#include "r_state.h"

namespace zx { namespace nodeholes {

// [Doruk-Aksoy] A subsector's hole triangles: all for a solid plane, and those it alone draws for a translucent one.
struct SubsectorFill { std::vector<HolePoint> all, first; };
static std::unordered_map<int, SubsectorFill> g_fills;

void ForgetHoles() { g_fills.clear(); }

void ForgetHole(int subsector) { g_fills.erase(subsector); }

void FindHoles()
{
	ForgetHoles();
	std::vector<LooseMiniseg> loose;
	std::vector<seg_t *> from;
	for (int i = 0; i < numsegs; i++)
	{
		seg_t &sg = segs[i];
		const subsector_t *const sub = sg.Subsector;
		if (sg.sidedef != NULL || sg.linedef != NULL || sg.PartnerSeg != NULL || sub == NULL || sub->render_sector == NULL) continue;
		loose.push_back({ (int)(sg.v1 - vertexes), (int)(sg.v2 - vertexes), { sg.v1->fx, sg.v1->fy },
			(int)(sub - subsectors), sub->render_sector->sectornum, sub->numlines > 2 });
		from.push_back(&sg);
	}
	if (loose.empty()) return;
	const NodeGaps gaps = ComputeNodeGaps(loose);
	for (const std::pair<int, int> &p : gaps.partners)
	{
		from[p.first]->PartnerSeg = from[p.second];
		from[p.second]->PartnerSeg = from[p.first];
	}
	for (const HoleFill &f : ComputeHoleFills(loose, gaps))
	{
		SubsectorFill &to = g_fills[f.subsector];
		to.all.insert(to.all.end(), f.triangles.begin(), f.triangles.end());
		if (f.first) to.first.insert(to.first.end(), f.triangles.begin(), f.triangles.end());
	}
	DPrintf("Nodes: %d minisegs linked, %d holes filled\n", (int)gaps.partners.size() * 2, (int)gaps.loops.size());
}

const std::vector<HolePoint> *FillFor(int subsector, bool solid)
{
	if (g_fills.empty()) return NULL;
	const std::unordered_map<int, SubsectorFill>::const_iterator it = g_fills.find(subsector);
	if (it == g_fills.end()) return NULL;
	const std::vector<HolePoint> &fill = solid ? it->second.all : it->second.first;
	return fill.empty() ? NULL : &fill;
}

}} // namespace zx::nodeholes
