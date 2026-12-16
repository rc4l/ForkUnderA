// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/gamecopy/polyobjs.h"
#include "features/gamecopy/computation/polysplit_compute.h"
#include "features/telemetry/telemetry.h"

#include "doomstat.h"  // [Doruk-Aksoy] i_compatflags
#include "g_level.h"   // [Doruk-Aksoy] COMPATF_POLYOBJ
#include "nodebuild.h"
#include "po_man.h"
#include "p_local.h"   // [rc4l] po_NumPolyobjs
#include "r_state.h"

#include <cstddef>
#include <memory>

namespace zx { namespace gamecopy {

namespace {

std::vector<std::unique_ptr<FMiniBSP>> g_copies;   // [rc4l] by subsector, NULL for none
std::vector<int> g_ticSubs;   // [Doruk-Aksoy] the subsectors the tic left a polyobject in
std::vector<int> g_subs;      // [Doruk-Aksoy] those the frame draws one in

// [Doruk-Aksoy] A polyobject's part in one subsector.
struct Piece
{
	int sub;
	TArray<FPolySeg> segs;
};

// [Doruk-Aksoy] What a frame needs of a polyobject to link it again: its sides, the subsector it all goes to under COMPATF_POLYOBJ, and its parts where the tic left it.
struct PolyAt
{
	std::vector<side_t *> walls;
	subsector_t *whole;
	std::vector<Piece> pieces;
};
std::vector<PolyAt> g_polys;

// [Doruk-Aksoy] The frame's own BSPs by subsector, kept for their storage, and whether this frame built each: 0 not, 1 with no polyobject, 2 with one.
std::vector<std::unique_ptr<FMiniBSP>> g_built;
std::vector<char> g_builtNow;
std::vector<RebuiltSub> g_rebuilt;

FNodeBuilder::FLevel g_level;
FNodeBuilder g_builder(g_level);   // [Doruk-Aksoy] apart from P_BuildPolyBSP's, which the fill uses

// [rc4l] Points p, which points into from's array of n elements, at the same element of to's.
template <class T> T *Remap(T *p, const TArray<T> &from, TArray<T> &to)
{
	if (p == NULL || from.Size() == 0) return p;
	const ptrdiff_t i = p - &from[0];
	return i >= 0 && i < (ptrdiff_t)from.Size() ? &to[(unsigned)i] : p;
}

// [rc4l] The BSP copied with its pointers into its own arrays pointed at the copy's.
void CopyBSP(const FMiniBSP &src, FMiniBSP &dst)
{
	dst.bDirty = false;
	dst.Nodes = src.Nodes;
	dst.Segs = src.Segs;
	dst.Subsectors = src.Subsectors;
	dst.Verts = src.Verts;
	for (unsigned i = 0; i < dst.Segs.Size(); i++)
	{
		dst.Segs[i].v1 = Remap(src.Segs[i].v1, src.Verts, dst.Verts);
		dst.Segs[i].v2 = Remap(src.Segs[i].v2, src.Verts, dst.Verts);
	}
	for (unsigned i = 0; i < dst.Subsectors.Size(); i++)
		dst.Subsectors[i].firstline = Remap(src.Subsectors[i].firstline, src.Segs, dst.Segs);
	for (unsigned i = 0; i < dst.Nodes.Size(); i++)
		for (int c = 0; c < 2; c++)
		{
			void *child = src.Nodes[i].children[c];
			if ((size_t)child & 1)
			{
				subsector_t *leaf = (subsector_t *)((BYTE *)child - 1);
				dst.Nodes[i].children[c] = (BYTE *)Remap(leaf, src.Subsectors, dst.Subsectors) + 1;
			}
			else dst.Nodes[i].children[c] = Remap((node_t *)child, src.Nodes, dst.Nodes);
		}
	for (unsigned i = 0; i < dst.Verts.Size(); i++) { dst.Verts[i].rc.x = dst.Verts[i].x; dst.Verts[i].rc.y = dst.Verts[i].y; }
}

// [Doruk-Aksoy] Splits segs along the level's BSP from node down as linking does, adding each subsector's part to pieces.
void SplitAlong(TArray<FPolySeg> segs, fixed_t cx, fixed_t cy, void *node, std::vector<Piece> &pieces)
{
	while (!((size_t)node & 1))
	{
		const node_t *bsp = (const node_t *)node;
		TArray<FPolySeg> lists[2];
		PO_SortSegsByPartition(segs, bsp, cx, cy, lists);
		if (lists[0].Size() != 0 && lists[1].Size() != 0) SplitAlong(lists[1], cx, cy, bsp->children[1], pieces);
		const int side = lists[0].Size() != 0 ? 0 : 1;
		segs = lists[side];
		node = bsp->children[side];
	}
	pieces.push_back({ int((subsector_t *)((BYTE *)node - 1) - subsectors), segs });
}

// [Doruk-Aksoy] Subsector s's BSP built from its own segs and the polyobject parts in it, into the frame's, as P_BuildPolyBSP and the fill make the tic's.
void BuildAt(int s, const std::vector<const TArray<FPolySeg> *> &parts)
{
	subsector_t *sub = &subsectors[s];
	g_level.Sides = sides;
	g_level.NumSides = numsides;
	g_level.Lines = lines;
	g_level.NumLines = numlines;
	g_builder.Clear();
	g_builder.AddSegs(sub->firstline, sub->numlines);
	for (const TArray<FPolySeg> *p : parts) g_builder.AddPolySegs(const_cast<FPolySeg *>(&(*p)[0]), (int)p->Size());
	g_builder.BuildMini(false);
	if (!g_built[s]) g_built[s].reset(new FMiniBSP());
	FMiniBSP &bsp = *g_built[s];
	g_builder.ExtractMini(&bsp);
	for (unsigned i = 0; i < bsp.Subsectors.Size(); i++) bsp.Subsectors[i].sector = sub->sector;
	for (unsigned i = 0; i < bsp.Segs.Size(); i++)
	{
		bsp.Segs[i].Subsector = sub;
		bsp.Segs[i].PartnerSeg = NULL;
	}
	for (unsigned i = 0; i < bsp.Verts.Size(); i++) { bsp.Verts[i].rc.x = bsp.Verts[i].x; bsp.Verts[i].rc.y = bsp.Verts[i].y; }
}

// [Doruk-Aksoy] Subsector s listed for building again, once.
void ListRebuilt(int s)
{
	if (g_builtNow[s] != 0) return;
	g_builtNow[s] = 1;
	g_rebuilt.push_back({ s, false });
}

// [Doruk-Aksoy] Forgets the last frame's own BSPs, leaving the tic's.
void ForgetFrame()
{
	for (const RebuiltSub &r : g_rebuilt) g_builtNow[r.sub] = 0;
	g_rebuilt.clear();
}

} // namespace

const FMiniBSP *PolyBSPOf(int subsector)
{
	if (subsector < 0 || subsector >= (int)g_copies.size()) return NULL;
	if (subsector < (int)g_builtNow.size() && g_builtNow[subsector] != 0) return g_builtNow[subsector] == 2 ? g_built[subsector].get() : NULL;
	return g_copies[subsector].get();
}

const std::vector<int> &PolySubsectors()
{
	return g_subs;
}

void InitPolyBSPs()
{
	g_copies.clear();
	g_ticSubs.clear();
	g_subs.clear();
	g_polys.clear();
	g_built.clear();
	g_builtNow.clear();
	g_rebuilt.clear();
}

void FillPolyBSPs()
{
	ZX_ZONE("copy/poly_fill");   // [rc4l] polyobjects linked, their BSPs built and copied
	ForgetFrame();
	if ((int)g_copies.size() != numsubsectors) g_copies.resize(numsubsectors);
	for (int s : g_ticSubs) g_copies[s].reset();
	g_ticSubs.clear();
	PO_LinkToSubsectors();
	g_polys.resize(po_NumPolyobjs);
	for (int i = 0; i < po_NumPolyobjs; i++)
	{
		PolyAt &at = g_polys[i];
		at.walls.clear();
		for (unsigned k = 0; k < polyobjs[i].Sidedefs.Size(); k++) at.walls.push_back(polyobjs[i].Sidedefs[k]);
		at.whole = (i_compatflags & COMPATF_POLYOBJ) ? polyobjs[i].CenterSubsector : NULL;
		at.pieces.clear();
		for (FPolyNode *pn = polyobjs[i].subsectorlinks; pn != NULL; pn = pn->snext)
		{
			subsector_t *sub = pn->subsector;
			const int s = int(sub - subsectors);
			at.pieces.push_back({ s, pn->segs });
			if (g_copies[s]) continue;
			// [rc4l] As AddPolyobjs builds it before walking it: missing or stale, and its segs owned by the subsector.
			if (sub->BSP == NULL || sub->BSP->bDirty)
			{
				sub->BuildPolyBSP();
				for (unsigned k = 0; k < sub->BSP->Segs.Size(); k++)
				{
					sub->BSP->Segs[k].Subsector = sub;
					sub->BSP->Segs[k].PartnerSeg = NULL;
				}
			}
			g_copies[s].reset(new FMiniBSP());
			CopyBSP(*sub->BSP, *g_copies[s]);
			g_ticSubs.push_back(s);
		}
	}
	g_subs = g_ticSubs;
	ZX_COUNT("copy/poly_subsectors", "subsectors", g_ticSubs.size());
}

void BlendPolyBSPs(const std::vector<PolyAway> &away)
{
	const bool wasRebuilt = !g_rebuilt.empty();
	ForgetFrame();
	if (away.empty())
	{
		if (wasRebuilt) g_subs = g_ticSubs;
		return;
	}
	ZX_ZONE("copy/poly_blend");   // [Doruk-Aksoy] polyobjects drawn away from the tic's end linked and built there
	if (g_built.size() != (size_t)numsubsectors)
	{
		g_built.resize(numsubsectors);
		g_builtNow.assign(numsubsectors, 0);
	}
	// [Doruk-Aksoy] Each polyobject away split where the frame draws it, the subsectors it leaves or enters listed.
	static std::vector<std::vector<Piece>> moved;
	static std::vector<int> movedOf;
	moved.resize(away.size());
	movedOf.assign(g_polys.size(), -1);
	for (size_t a = 0; a < away.size(); a++)
	{
		const int poly = away[a].poly;
		if (poly < 0 || poly >= (int)g_polys.size()) continue;
		const PolyAt &at = g_polys[poly];
		movedOf[poly] = int(a);
		TArray<FPolySeg> segs;
		for (side_t *wall : at.walls) segs.Push(PO_RenderSeg(wall));
		moved[a].clear();
		if (segs.Size() == 0) continue;
		if (at.whole != NULL) moved[a].push_back({ int(at.whole - subsectors), segs });
		else SplitAlong(segs, away[a].cx, away[a].cy, numnodes > 0 ? (void *)(nodes + numnodes - 1) : (void *)((BYTE *)subsectors + 1), moved[a]);
		for (const Piece &p : at.pieces) ListRebuilt(p.sub);
		for (const Piece &p : moved[a]) ListRebuilt(p.sub);
	}
	// [Doruk-Aksoy] Each listed subsector built from the parts in it, the away polyobjects' where the frame draws them and the others' where the tic left them.
	std::vector<const TArray<FPolySeg> *> parts;
	for (RebuiltSub &r : g_rebuilt)
	{
		parts.clear();
		for (size_t i = 0; i < g_polys.size(); i++)
		{
			const std::vector<Piece> &pieces = movedOf[i] >= 0 ? moved[movedOf[i]] : g_polys[i].pieces;
			for (const Piece &p : pieces)
				if (p.sub == r.sub && p.segs.Size() != 0) parts.push_back(&p.segs);
		}
		r.holds = !parts.empty();
		if (r.holds) BuildAt(r.sub, parts);
		g_builtNow[r.sub] = r.holds ? 2 : 1;
	}
	g_subs = ComputeFrameSubsectors(g_ticSubs, g_rebuilt);
}

}} // namespace zx::gamecopy
