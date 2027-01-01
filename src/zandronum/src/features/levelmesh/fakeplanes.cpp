// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <algorithm>      // [Doruk-Aksoy] sort, unique
#include "features/fakeflat/fakeflat.h"   // [rc4l] ViewDependent
#include "features/levelmesh/fakeplanes.h"
#include "r_defs.h"
#include "r_state.h"
#include "r_sky.h"        // skyflatnum
#include "p_lnspec.h"     // Line_Horizon
#include "p_3dfloors.h"   // FF_FIX, for AddLowerMissingTexture's exception
#include "features/materials/materials.h"   // [rc4l] MaterialForTextureId, the test Process makes for a tier's texture
#include "c_dispatch.h"   // CCMD
#include "stats.h"        // cycle_t
#include "features/telemetry/telemetry.h"   // [Doruk-Aksoy] ZX_ZONE, the fill's stages
#include "d_player.h"     // players, for the sample move
#include "doomstat.h"     // consoleplayer
#include <cstddef>        // [Doruk-Aksoy] size_t
#include "features/level-patch/levelpatch.h"
#include "features/levelmesh/computation/keychains_compute.h"

namespace zx { namespace levelmesh {

static TArray<FillSeg> g_fillSegs;
static TArray<int> g_fillFirst, g_fillCount;
static std::vector<FakePlane> g_planes;              // [rc4l] by subsector, subsector i's from g_planeStart[i] to g_planeStart[i + 1]
static std::vector<int> g_planeStart;
static std::vector<int> g_modelSubs, g_modelStart;   // [rc4l] the same by model sector, the subsectors carrying a plane modelled on it


static bool IsSky(const sector_t *s, int plane) { return s->rc.GetTexture(plane) == skyflatnum; }

static bool Sloped(const secplane_core_t &p) { return (p.a | p.b) != 0; }

static bool ClosedAtFloor(const sector_t *s)
{
	return ComputeClosedAtFloor(Sloped(s->rc.floorplane) || Sloped(s->rc.ceilingplane), s->rc.GetPlaneTexZ(sector_t::floor).Raw(),
		s->rc.GetPlaneTexZ(sector_t::ceiling).Raw());
}

// [rc4l] DoOneSectorUpper's test for a texture on the edge it stops at.
static bool HasTexture(const side_t *side, int part)
{
	if (side == NULL) return false;
	FTexture *tex = TexMan[side->rc.GetTexture(part)];
	return tex != NULL && tex->UseType != FTexture::TEX_Null;
}

// [rc4l] A seg GL might leave a missing upper or lower on: what holds still while the level runs, and what it filed as the heights last stood.
struct Candidate
{
	int seg;                            // [Doruk-Aksoy] -1 for a place no seg has
	int front, back;                    // [Doruk-Aksoy] the sectors it is listed under
	bool topTextured, bottomTextured;   // [rc4l] Process's own test, FMaterial::ValidateTexture
	WallFiling files;
};
static std::vector<Candidate> g_candidates;
static std::vector<int> g_filing;                    // [Doruk-Aksoy] the segs of the candidates that file a missing texture, in order
static bool g_filingChanged = false;                 // [Doruk-Aksoy] one of them files something else since the last filing
static std::vector<int> g_edgeOf;                    // [Doruk-Aksoy] each seg's far sector, whose moves change its far heights, -1 for a seg onto no other sector
static KeyChains g_candsBy;                          // [rc4l] by sector, the candidates it fronts or backs (item i is candidate i / 2)
static KeyChains g_edgesBy;                          // [rc4l] by sector, the edges it is the far side of
static std::vector<int> g_spareCands;                // [Doruk-Aksoy] candidates' places a change of the level freed
static std::vector<int> g_owedSegs, g_owedSubs;      // [Doruk-Aksoy] what features/level-edit changed since the last recompute
static std::vector<int> g_visitedUp, g_visitedDown;  // [Doruk-Aksoy] the subsectors the last floods came to
static std::vector<int> g_candOfSeg;                 // [rc4l] each seg's candidate, -1 for none
static TArray<int> g_sideTop, g_sideBottom;          // [rc4l] each side's upper and lower texture as last seen
static bool g_staticBuilt = false;
static double g_stageMs[4];   // [rc4l] the last recompute's stages: candidates, filing, fills, grouping
static int g_lastEvaluated = 0, g_lastEntries = 0;
// [Doruk-Aksoy] The last floods' filing and the edges they read, and the filing's slots kept between recomputes.
static std::vector<MissingEntry> g_lastUp, g_lastDown;
static std::vector<FloodCheck> g_checksUp, g_checksDown;
static std::vector<int> g_upOf, g_downOf;
static bool g_fillsKnown = false;

static bool Validates(const side_t *side, int part) { return zx::materials::MaterialForTextureId(side->rc.GetTexture(part)) != NULL; }

static void NoteSideTextures(int side)
{
	g_sideTop[side] = sides[side].rc.GetTexture(side_t::top).GetIndex();
	g_sideBottom[side] = sides[side].rc.GetTexture(side_t::bottom).GetIndex();
}

static void ReadSub(int i)
{
	g_fillFirst[i] = int(subsectors[i].firstline - segs);
	g_fillCount[i] = (int)subsectors[i].numlines;
}

// [Doruk-Aksoy] A seg's place in the lists, gone before it is read again.
static void ForgetSeg(int i)
{
	if (g_edgeOf[(size_t)i] >= 0) ComputeChainDrop(g_edgesBy, g_edgeOf[(size_t)i], i);
	g_edgeOf[(size_t)i] = -1;
	const int at = g_candOfSeg[(size_t)i];
	if (at < 0) return;
	Candidate &c = g_candidates[(size_t)at];
	ComputeChainDrop(g_candsBy, c.front, 2 * at);
	ComputeChainDrop(g_candsBy, c.back, 2 * at + 1);
	if (c.files.up || c.files.down) g_filingChanged = true;
	ComputeNoteFiling(g_filing, i, false);
	c = Candidate();
	c.seg = -1;
	g_spareCands.push_back(at);
	g_candOfSeg[(size_t)i] = -1;
}

static void ReadSeg(int i)
{
	const seg_t &sg = segs[i];
	FillSeg &f = g_fillSegs[i];
	f = FillSeg();
	const sector_t *front = sg.frontsector, *back = sg.backsector;
	f.closed = back == NULL || sg.PartnerSeg == NULL || zx::fakeflat::ViewDependent(back);
	if (f.closed) return;
	f.backSub = int(sg.PartnerSeg->Subsector - subsectors);
	f.sectorEdge = front != back && sg.linedef != NULL;
	f.topTextured = HasTexture(sg.sidedef, side_t::top);
	f.bottomTextured = HasTexture(sg.sidedef, side_t::bottom);
	if (f.sectorEdge) { g_edgeOf[(size_t)i] = back->sectornum; ComputeChainAdd(g_edgesBy, back->sectornum, i); }

	const subsector_t *sub = sg.Subsector;
	const bool hasSideAndLine = sg.sidedef != NULL && sg.linedef != NULL && front != NULL && sub != NULL;
	if (!ComputeIsFillCandidate(hasSideAndLine, hasSideAndLine && (sg.linedef->rc.flags & (ML_TWOSIDED | ML_3DMIDTEX)) != 0,
			hasSideAndLine && sg.linedef->rc.special == Line_Horizon, hasSideAndLine && sub->render_sector == sub->sector,
			hasSideAndLine && front == sub->sector, hasSideAndLine && zx::fakeflat::ViewDependent(front)))
		return;
	Candidate c = {};
	c.seg = i;
	c.front = front->sectornum;
	c.back = back->sectornum;
	c.topTextured = Validates(sg.sidedef, side_t::top);
	c.bottomTextured = Validates(sg.sidedef, side_t::bottom);
	int at = (int)g_candidates.size();
	if (g_spareCands.empty()) g_candidates.push_back(c);
	else { at = g_spareCands.back(); g_spareCands.pop_back(); g_candidates[(size_t)at] = c; }
	g_candOfSeg[(size_t)i] = at;
	ComputeChainAdd(g_candsBy, c.front, 2 * at);
	ComputeChainAdd(g_candsBy, c.back, 2 * at + 1);
}

// [rc4l] What the fill reads of the level that holds still: which segs join which subsectors, which could leave a gap at all, and which sectors each depends on, with textures read again when a side's change (RefreshSide).
static void BuildStatic()
{
	g_fillSegs.Resize((unsigned)numsegs);
	g_fillFirst.Resize((unsigned)numsubsectors);
	g_fillCount.Resize((unsigned)numsubsectors);
	g_edgeOf.assign((size_t)numsegs, -1);
	g_edgesBy = KeyChains();
	g_candsBy = KeyChains();
	g_spareCands.clear();
	g_owedSegs.clear();
	g_owedSubs.clear();
	g_candidates.clear();
	g_filing.clear();
	g_filingChanged = true;
	g_candOfSeg.assign((size_t)numsegs, -1);
	for (int i = 0; i < numsubsectors; i++) ReadSub(i);
	for (int i = 0; i < numsegs; i++) ReadSeg(i);
	g_sideTop.Resize((unsigned)numsides);
	g_sideBottom.Resize((unsigned)numsides);
	for (int i = 0; i < numsides; i++) NoteSideTextures(i);
	g_staticBuilt = true;
}

// [rc4l] An edge's far planes as gl_FakeFlat gives them.
static void RefreshEdge(int seg)
{
	FillSeg &f = g_fillSegs[seg];
	const sector_t *back = segs[seg].backsector;
	f.farFloor = back->rc.GetPlaneTexZ(sector_t::floor).Raw();
	f.farCeil = ClosedAtFloor(back) ? f.farFloor : back->rc.GetPlaneTexZ(sector_t::ceiling).Raw();
	f.farCeilSloped = Sloped(back->rc.ceilingplane);
	f.farFloorSloped = Sloped(back->rc.floorplane);
}

// [rc4l] Whether GLWall::Process leaves a missing upper or lower on the candidate's wall as the heights stand, and at what height.
static void Evaluate(Candidate &c)
{
	const WallFiling was = c.files;
	const seg_t &sg = segs[c.seg];
	const sector_t *front = sg.frontsector, *back = sg.backsector;
	MissingTierInput in = {};
	const vertex_t *ends[2] = { sg.v1, sg.v2 };
	const bool closed = ClosedAtFloor(back);
	for (int k = 0; k < 2; k++)
	{
		in.ffh[k] = front->rc.floorplane.ZatPoint(ends[k]).Raw();
		in.fch[k] = front->rc.ceilingplane.ZatPoint(ends[k]).Raw();
		in.bfh[k] = back->rc.floorplane.ZatPoint(ends[k]).Raw();
		in.bch[k] = closed ? in.bfh[k] : back->rc.ceilingplane.ZatPoint(ends[k]).Raw();
	}
	in.frontFloorSky = IsSky(front, sector_t::floor);
	in.frontCeilSky = IsSky(front, sector_t::ceiling);
	in.backFloorSky = IsSky(back, sector_t::floor);
	in.backCeilSky = IsSky(back, sector_t::ceiling);
	in.polyobj = !!(sg.sidedef->rc.Flags & WALLF_POLYOBJ);
	in.partnerOk = !(sg.PartnerSeg->Subsector->hacked & 4);

	in.textured = c.topTextured;
	in.sloped = Sloped(front->rc.ceilingplane) || Sloped(back->rc.ceilingplane);
	c.files.up = ComputeMissingUpper(in, c.files.upZ);

	// [rc4l] AddLowerMissingTexture leaves a transparent door's lowered floor and an FF_FIX 3D floor's deliberate gap alone.
	const bool doorHack = back->transdoor && back->transdoorheight == back->rc.GetPlaneTexZ(sector_t::floor);
	const bool fixHack = back->e != NULL && back->e->rcXFloor.ffloors.Size() > 0 &&
		(back->e->rcXFloor.ffloors[0]->flags & (FF_FIX | FF_SEETHROUGH)) == FF_FIX;
	in.textured = c.bottomTextured;
	in.sloped = Sloped(front->rc.floorplane) || Sloped(back->rc.floorplane);
	c.files.down = !doorHack && !fixHack && ComputeMissingLower(in, c.files.downZ);
	if (ComputeSameFiling(was, c.files)) return;
	ComputeNoteFiling(g_filing, c.seg, c.files.up || c.files.down);
	g_filingChanged = true;
}

// [rc4l] A side's segs with its new upper and lower textures, the edges the fill stops at and the candidates it files from.
static int RefreshSide(int side)
{
	int evaluated = 0;
	for (int k = 0; k < sides[side].numsegs; k++)
	{
		const int seg = int(sides[side].segs[k] - segs);
		FillSeg &f = g_fillSegs[seg];
		f.topTextured = HasTexture(&sides[side], side_t::top);
		f.bottomTextured = HasTexture(&sides[side], side_t::bottom);
		const int c = g_candOfSeg[(size_t)seg];
		if (c < 0) continue;
		g_candidates[(size_t)c].topTextured = Validates(&sides[side], side_t::top);
		g_candidates[(size_t)c].bottomTextured = Validates(&sides[side], side_t::bottom);
		Evaluate(g_candidates[(size_t)c]);
		evaluated++;
	}
	return evaluated;
}

// [rc4l] The edges and candidates the moved sectors touch read again, every one of them with no list; returns how many candidates were.
static int RefreshFor(const TArray<int> *moved)
{
	if (moved == NULL)
	{
		int read = 0;
		for (int seg = 0; seg < numsegs; seg++)
		{
			if (g_edgeOf[(size_t)seg] >= 0) RefreshEdge(seg);
			const int at = g_candOfSeg[(size_t)seg];
			if (at >= 0) { Evaluate(g_candidates[(size_t)at]); read++; }
		}
		return read;
	}
	int evaluated = 0;
	for (unsigned m = 0; m < moved->Size(); m++)
	{
		const int s = (*moved)[m];
		if (s < 0 || s >= numsectors) continue;
		for (int k = g_edgesBy.First(s); k >= 0; k = g_edgesBy.next[(size_t)k]) RefreshEdge(k);
		for (int k = g_candsBy.First(s); k >= 0; k = g_candsBy.next[(size_t)k]) { Evaluate(g_candidates[(size_t)k / 2]); evaluated++; }
	}
	return evaluated;
}

bool SideTexturesChanged(int side)
{
	if (side < 0 || (unsigned)side >= g_sideTop.Size()) return false;
	const int top = sides[side].rc.GetTexture(side_t::top).GetIndex(), bottom = sides[side].rc.GetTexture(side_t::bottom).GetIndex();
	if (top == g_sideTop[side] && bottom == g_sideBottom[side]) return false;
	g_sideTop[side] = top;
	g_sideBottom[side] = bottom;
	return true;
}

// [Doruk-Aksoy] The segs and subsectors features/level-edit changed, read again with the segs across from them, whose answers rest on those subsectors.
static void ReadOwed()
{
	if (g_owedSegs.empty() && g_owedSubs.empty()) return;
	const int hadSides = (int)g_sideTop.Size();
	g_sideTop.Resize((unsigned)numsides);
	g_sideBottom.Resize((unsigned)numsides);
	for (int i = hadSides; i < numsides; i++) NoteSideTextures(i);
	for (int sub : g_owedSubs)
	{
		// [Doruk-Aksoy] Floods that never came to a changed subsector go as they went.
		if ((size_t)sub < g_visitedUp.size() && g_visitedUp[(size_t)sub] != 0) g_fillsKnown = false;
		if ((size_t)sub < g_visitedDown.size() && g_visitedDown[(size_t)sub] != 0) g_fillsKnown = false;
		ReadSub(sub);
		for (int k = 0; k < g_fillCount[sub]; k++)
		{
			const int seg = g_fillFirst[sub] + k;
			g_owedSegs.push_back(seg);
			if (segs[seg].PartnerSeg != NULL) g_owedSegs.push_back(int(segs[seg].PartnerSeg - segs));
		}
	}
	std::sort(g_owedSegs.begin(), g_owedSegs.end());
	g_owedSegs.erase(std::unique(g_owedSegs.begin(), g_owedSegs.end()), g_owedSegs.end());
	for (int seg : g_owedSegs)
	{
		ForgetSeg(seg);
		ReadSeg(seg);
		if (segs[seg].sidedef != NULL) NoteSideTextures(int(segs[seg].sidedef - sides));
		if (g_edgeOf[(size_t)seg] >= 0) RefreshEdge(seg);
		if (g_candOfSeg[(size_t)seg] >= 0) Evaluate(g_candidates[(size_t)g_candOfSeg[(size_t)seg]]);
	}
	g_owedSegs.clear();
	g_owedSubs.clear();
}

// [rc4l] Recompute's body: moved and sides NULL read every candidate again, else only what they touch.
static void Recompute(TArray<int> &changedSubs, const TArray<int> *moved, const TArray<int> *sides)
{
	if (segs == NULL || subsectors == NULL || numsubsectors <= 0) return;
	cycle_t stage[4];
	for (int i = 0; i < 4; i++) stage[i].Reset();
	const bool rebuild = !g_staticBuilt || g_fillSegs.Size() != (unsigned)numsegs;
	if (rebuild) BuildStatic();
	else ReadOwed();
	stage[0].Clock();
	g_lastEvaluated = RefreshFor(rebuild ? NULL : moved);
	for (unsigned i = 0; !rebuild && sides != NULL && i < sides->Size(); i++)
		if ((*sides)[i] >= 0 && (*sides)[i] < numsides) g_lastEvaluated += RefreshSide((*sides)[i]);
	stage[0].Unclock();
	stage[1].Clock();
	ZX_ZONE("mesh/fills_recompute");   // [Doruk-Aksoy] filing, flooding and grouping
	// [Doruk-Aksoy] Walls that all file what they did leave the last filing standing, its heights with it.
	const bool refile = !g_fillsKnown || g_filingChanged;
	g_filingChanged = false;
	std::vector<MissingEntry> up, down;
	if (g_upOf.size() != (size_t)numsubsectors) { g_upOf.assign((size_t)numsubsectors, -1); g_downOf.assign((size_t)numsubsectors, -1); }
	for (size_t i = 0; refile && i < g_filing.size(); i++)
	{
		const Candidate &c = g_candidates[(size_t)g_candOfSeg[(size_t)g_filing[i]]];
		const seg_t &sg = segs[c.seg];
		const int sub = int(sg.Subsector - subsectors);
		if (c.files.up) ComputeFileMissing(up, g_upOf, true, sub, c.files.upZ, sg.backsector->sectornum);
		if (c.files.down) ComputeFileMissing(down, g_downOf, false, sub, c.files.downZ, sg.backsector->sectornum);
	}
	// [Doruk-Aksoy] Only the slots this filing used go back to empty, not one a subsector of the level.
	for (const MissingEntry &e : up) g_upOf[(size_t)e.sub] = -1;
	for (const MissingEntry &e : down) g_downOf[(size_t)e.sub] = -1;
	stage[1].Unclock();
	// [Doruk-Aksoy] The same filing, each edge the floods read coming out as it did, floods the same, so the planes stand as they are and their heights follow their models.
	const bool same = !rebuild && moved != NULL && g_fillsKnown &&
		ComputeSameFloods(true, g_lastUp, refile ? up : g_lastUp, g_checksUp, &g_fillSegs[0], (int)g_fillSegs.Size()) &&
		ComputeSameFloods(false, g_lastDown, refile ? down : g_lastDown, g_checksDown, &g_fillSegs[0], (int)g_fillSegs.Size());
	if (refile) { g_lastUp.swap(up); g_lastDown.swap(down); }
	g_lastEntries = (int)(g_lastUp.size() + g_lastDown.size());
	if (same)
	{
		ZX_COUNT("mesh/fills_kept", "recomputes", 1);
		return;
	}
	stage[2].Clock();
	ZX_COUNT("mesh/fill_entries", "entries", g_lastEntries);
	std::vector<FakePlane> planes = ComputeFakePlanes(true, g_lastUp, &g_fillSegs[0], &g_fillFirst[0], &g_fillCount[0], numsubsectors, &g_checksUp, &g_visitedUp);
	const std::vector<FakePlane> lower = ComputeFakePlanes(false, g_lastDown, &g_fillSegs[0], &g_fillFirst[0], &g_fillCount[0], numsubsectors, &g_checksDown, &g_visitedDown);
	g_fillsKnown = true;
	planes.insert(planes.end(), lower.begin(), lower.end());
	stage[2].Unclock();
	stage[3].Clock();

	std::vector<FakePlane> now;
	std::vector<int> nowStart;
	ComputeGroupPlanes(planes, numsubsectors, false, now, nowStart);
	for (int sub : ComputeChangedSubs(g_planes, g_planeStart, now, nowStart, numsubsectors)) changedSubs.Push(sub);
	ZX_COUNT("mesh/fill_subs_changed", "subsectors", changedSubs.Size());
	g_planes.swap(now);
	g_planeStart.swap(nowStart);

	std::vector<FakePlane> byModel;
	ComputeGroupPlanes(g_planes, numsectors, true, byModel, g_modelStart);
	g_modelSubs.resize(byModel.size());
	for (size_t i = 0; i < byModel.size(); i++) g_modelSubs[i] = byModel[i].sub;
	stage[3].Unclock();
	for (int i = 0; i < 4; i++) g_stageMs[i] = stage[i].TimeMS();
}

void RecomputeAllFakePlanes(TArray<int> &changedSubs) { Recompute(changedSubs, NULL, NULL); }

void RecomputeFakePlanesFor(TArray<int> &changedSubs, const TArray<int> &movedSectors, const TArray<int> &changedSides)
{
	Recompute(changedSubs, &movedSectors, &changedSides);
}

const FakePlane *FakePlanesFor(int sub, int &count)
{
	count = 0;
	if (sub < 0 || (size_t)sub + 1 >= g_planeStart.size()) return NULL;
	count = g_planeStart[sub + 1] - g_planeStart[sub];
	return count > 0 ? &g_planes[g_planeStart[sub]] : NULL;
}

const int *FakeSubsModelledOn(int sector, int &count)
{
	count = 0;
	if (sector < 0 || (size_t)sector + 1 >= g_modelStart.size()) return NULL;
	count = g_modelStart[sector + 1] - g_modelStart[sector];
	return count > 0 ? &g_modelSubs[g_modelStart[sector]] : NULL;
}

void PatchFakePlanes(const leveledit::LevelPatch &patch)
{
	if (!g_staticBuilt) return;
	g_owedSegs.insert(g_owedSegs.end(), patch.segs.begin(), patch.segs.end());
	g_owedSubs.insert(g_owedSubs.end(), patch.subsectors.begin(), patch.subsectors.end());
	// [Doruk-Aksoy] What went along is as high as it was but where a plane slopes.
	const auto slopes = [](const sector_t *s) { return s != NULL && (Sloped(s->rc.floorplane) || Sloped(s->rc.ceilingplane)); };
	for (int sub : patch.carried)
		for (DWORD k = 0; k < subsectors[sub].numlines; k++)
		{
			const seg_t &seg = subsectors[sub].firstline[k];
			if (g_candOfSeg[(size_t)(&seg - segs)] >= 0 && (slopes(seg.frontsector) || slopes(seg.backsector))) g_owedSegs.push_back(int(&seg - segs));
		}
}

void ClearFakePlanes()
{
	g_planes.clear();
	g_planeStart.clear();
	g_modelSubs.clear();
	g_modelStart.clear();
	g_staticBuilt = false;
	g_fillsKnown = false;
	g_lastUp.clear(); g_lastDown.clear();
	g_checksUp.clear(); g_checksDown.clear();
	g_upOf.clear(); g_downOf.clear();
	g_visitedUp.clear(); g_visitedDown.clear();
	g_owedSegs.clear(); g_owedSubs.clear();
}

}} // namespace zx::levelmesh
