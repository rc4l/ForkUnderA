// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/gamecopy/polyobjs.h"
#include "features/gamecopy/computation/polyparts_compute.h"
#include "features/gamecopy/computation/polysplit_compute.h"
#include "features/jobs/computation/laneonce_compute.h"
#include "features/jobs/jobs.h"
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

// [Doruk-Aksoy] A polyobject's part in one subsector.
struct Piece
{
	int sub;
	TArray<FPolySeg> segs;
};

// [Doruk-Aksoy] A polyobject split along the level's BSP, and a number no other split has.
struct Split
{
	std::vector<Piece> pieces;
	unsigned serial = 0;
};

// [Doruk-Aksoy] What a frame needs of a polyobject: its sides, the subsector it all goes to under COMPATF_POLYOBJ, its split where the tic left it at cx, cy, made only once a frame draws it there, and its split where the frame draws it when away from there.
struct PolyAt
{
	std::vector<side_t *> walls;
	subsector_t *whole = NULL;
	fixed_t cx = 0, cy = 0;
	unsigned moveSerial = 0;
	Split tic, blended;
	bool away = false, ticStale = true;
	const Split &Shown() const { return away ? blended : tic; }
};
std::vector<PolyAt> g_polys;
bool g_anyAway = false;
bool g_partsStale = true;   // [Doruk-Aksoy] whether a fill since the last arranging may have moved a polyobject
unsigned g_splitSerial = 0;

PolyParts g_parts;
int g_partsFor = -1;   // [Doruk-Aksoy] the subsector count g_parts was reset for

// [Doruk-Aksoy] A cell's BSP, built for its parts' stamp.
struct Built
{
	zx::jobs::LaneOnce once;
	FMiniBSP bsp;
};
std::vector<std::unique_ptr<Built>> g_built;

// [Doruk-Aksoy] Splits segs along the level's BSP from node down as linking does, adding each subsector's part to pieces.
void SplitAlong(TArray<FPolySeg> &segs, fixed_t cx, fixed_t cy, void *node, std::vector<Piece> &pieces)
{
	PolyBox box = PO_BoxOf(segs);
	while (!((size_t)node & 1))
	{
		const node_t *bsp = (const node_t *)node;
		TArray<FPolySeg> lists[2];
		int side = PO_SplitByPartition(segs, box, bsp, cx, cy, lists);
		if (side == kPolySegSplit)
		{
			SplitAlong(lists[1], cx, cy, bsp->children[1], pieces);
			segs = lists[0];
			box = PO_BoxOf(segs);
			side = kPolySegFront;
		}
		node = bsp->children[side];
	}
	pieces.push_back({ int((subsector_t *)((BYTE *)node - 1) - subsectors), segs });
}

// [Doruk-Aksoy] Polyobjects a lane splits at a time.
const int kSplitChunk = 1;

// [Doruk-Aksoy] A polyobject to split where the copy's vertices stand, its center at cx, cy, into its blended split or its tic's.
struct SplitWork { int poly; fixed_t cx, cy; bool away; };
void SplitShown(const SplitWork &w)
{
	PolyAt &at = g_polys[w.poly];
	std::vector<Piece> &pieces = (w.away ? at.blended : at.tic).pieces;
	pieces.clear();
	TArray<FPolySeg> segs;
	for (side_t *wall : at.walls) segs.Push(PO_RenderSeg(wall));
	if (segs.Size() == 0) return;
	if (at.whole != NULL) pieces.push_back({ int(at.whole - subsectors), segs });
	else SplitAlong(segs, w.cx, w.cy, numnodes > 0 ? (void *)(nodes + numnodes - 1) : (void *)((BYTE *)subsectors + 1), pieces);
}

// [Doruk-Aksoy] The BSP of the subsector of `parts`, all in one, built from its own segs and them, as AddPolyobjs builds it before walking it.
void BuildFrom(const std::vector<PolyPart> &parts, FMiniBSP &bsp)
{
	ZX_ZONE("copy/poly_build");   // [Doruk-Aksoy] a walk's first need of a subsector's polyobject BSP since its parts changed, summed over the lanes
	ZX_COUNT("copy/poly_built", "subsectors", 1);
	thread_local FNodeBuilder::FLevel level;
	thread_local FNodeBuilder builder(level);
	const auto segsOf = [](const PolyPart &p) -> const Piece & { return g_polys[p.poly].Shown().pieces[p.piece]; };
	subsector_t *sub = &subsectors[segsOf(parts[0]).sub];
	level.Sides = sides;
	level.NumSides = numsides;
	level.Lines = lines;
	level.NumLines = numlines;
	builder.Clear();
	builder.AddSegs(sub->firstline, sub->numlines);
	for (const PolyPart &p : parts)
	{
		const TArray<FPolySeg> &segs = segsOf(p).segs;
		builder.AddPolySegs(const_cast<FPolySeg *>(&segs[0]), (int)segs.Size());
	}
	builder.BuildMini(false, true);
	builder.ExtractMini(&bsp);
	for (unsigned i = 0; i < bsp.Subsectors.Size(); i++) bsp.Subsectors[i].sector = sub->sector;
	for (unsigned i = 0; i < bsp.Segs.Size(); i++)
	{
		bsp.Segs[i].Subsector = sub;
		bsp.Segs[i].PartnerSeg = NULL;
	}
	for (unsigned i = 0; i < bsp.Verts.Size(); i++) { bsp.Verts[i].rc.x = bsp.Verts[i].x; bsp.Verts[i].rc.y = bsp.Verts[i].y; }
}

// [Doruk-Aksoy] Arranges the subsectors' parts as the polyobjects now show.
void Arrange()
{
	g_parts.Begin();
	for (size_t i = 0; i < g_polys.size(); i++)
	{
		const Split &split = g_polys[i].Shown();
		for (size_t k = 0; k < split.pieces.size(); k++)
			if (split.pieces[k].segs.Size() != 0) g_parts.Add(split.pieces[k].sub, { int(i), int(k), split.serial });
	}
	g_parts.End();
	while ((int)g_built.size() < g_parts.Cells()) g_built.emplace_back(new Built());
}

} // namespace

int PolyCellOf(int subsector)
{
	return g_parts.CellOf(subsector);
}

int PolyCells()
{
	return g_parts.Cells();
}

const FMiniBSP &PolyBSPIn(int cell)
{
	Built &built = *g_built[cell];
	built.once.Ensure(g_parts.StampOf(cell), [&] { BuildFrom(g_parts.PartsIn(cell), built.bsp); });
	return built.bsp;
}

void InitPolyBSPs()
{
	g_polys.clear();
	g_anyAway = false;
	g_partsStale = true;
	g_parts.Reset(0);
	g_partsFor = -1;
	g_built.clear();
}

void FillPolyBSPs()
{
	ZX_ZONE("copy/poly_fill");   // [Doruk-Aksoy] polyobjects that moved found
	if (g_partsFor != numsubsectors)
	{
		InitPolyBSPs();
		g_parts.Reset(numsubsectors);
		g_partsFor = numsubsectors;
	}
	g_polys.resize(po_NumPolyobjs);
	int moved = 0;
	for (int i = 0; i < po_NumPolyobjs; i++)
	{
		const FPolyObj &po = polyobjs[i];
		PolyAt &at = g_polys[i];
		at.whole = (i_compatflags & COMPATF_POLYOBJ) ? po.CenterSubsector : NULL;
		at.cx = po.CenterSpot.x;
		at.cy = po.CenterSpot.y;
		if (at.moveSerial == po.moveSerial && !at.walls.empty()) continue;
		moved++;
		at.moveSerial = po.moveSerial;
		at.ticStale = true;
		at.walls.assign(po.Sidedefs.Size() ? &po.Sidedefs[0] : NULL, po.Sidedefs.Size() ? &po.Sidedefs[0] + po.Sidedefs.Size() : NULL);
	}
	g_partsStale |= moved > 0;
	ZX_COUNT("copy/poly_moved", "polyobjects", moved);
}

void BlendPolyBSPs(const std::vector<PolyAway> &away)
{
	if (away.empty() && !g_anyAway && !g_partsStale) return;
	ZX_ZONE("copy/poly_blend");   // [Doruk-Aksoy] polyobjects split where the frame draws them
	for (PolyAt &at : g_polys) at.away = false;
	g_anyAway = !away.empty();
	g_partsStale = false;
	static std::vector<SplitWork> work;
	work.clear();
	for (const PolyAway &a : away)
	{
		if (a.poly < 0 || a.poly >= (int)g_polys.size() || g_polys[a.poly].away) continue;
		g_polys[a.poly].away = true;
		g_polys[a.poly].blended.serial = ++g_splitSerial;
		work.push_back({ a.poly, a.cx, a.cy, true });
	}
	// [Doruk-Aksoy] The tic's own split only for a polyobject this frame draws there, since one turning is drawn away from it in nearly every frame.
	for (int i = 0; i < (int)g_polys.size(); i++)
	{
		PolyAt &at = g_polys[i];
		if (at.away || !at.ticStale) continue;
		at.ticStale = false;
		at.tic.serial = ++g_splitSerial;
		work.push_back({ i, at.cx, at.cy, false });
	}
	// [Doruk-Aksoy] Each polyobject's split is its own, so the frame's lanes share them; one by one they took 0.34 ms of an Ar Luminae frame.
	const auto split = [](int lo, int hi, int) { for (int i = lo; i < hi; i++) SplitShown(work[i]); };
	zx::jobs::Pool().ParallelChunks((int)work.size(), kSplitChunk, split);
	Arrange();
	ZX_COUNT("copy/poly_split", "polyobjects", work.size());
	ZX_COUNT("copy/poly_subsectors", "subsectors", g_parts.Subsectors().size());
}

}} // namespace zx::gamecopy
