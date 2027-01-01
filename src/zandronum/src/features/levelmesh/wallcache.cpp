// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <stddef.h>   // offsetof, for the cached-record guard
#include "features/fakeflat/fakeflat.h"   // [rc4l] ViewDependent
#include "features/levelmesh/wallcache.h"
#include "features/gamecopy/select.h"   // [rc4l] LiveSel, CopySel
#include "features/levelmesh/computation/wallcache_compute.h"   // [rc4l] SideLook, SectorLook
#include "features/levelmesh/captureshading.h"
#include "features/levelmesh/flatmesh.h"
#include "features/jobs/jobs.h"
#include "features/levelmesh/fakeplanes.h"   // [rc4l] SideTexturesChanged, for the fills a switch can open or close
#include "features/levelmesh/computation/flatmesh_compute.h"
#include "features/levelmesh/computation/lift_compute.h"   // [Doruk-Aksoy] the lift table and when a wall may lift
#include "i_system.h"   // [Doruk-Aksoy] I_MSTime, how long a lifted wall has stood still
#include "features/level-patch/levelpatch.h"
#include "features/level-patch/spareslots.h"   // [Doruk-Aksoy] the spare slots a map keeps
#include <algorithm>
#include <cstdint>   // [Doruk-Aksoy] uintptr_t, for the lift shape
#include <unordered_set>
#include <vector>

#include "r_defs.h"
#include "r_state.h"
#include "p_3dfloors.h"   // F3DFloor, for the 3D floor wall faces
#include "features/gamecopy/xfloors.h"   // [rc4l] the copied 3D floors and light lists
#include "features/levelmesh/computation/lightband_compute.h"   // [rc4l] BandPlane, the band boundaries in map units
#include "doomdata.h"
#include "r_sky.h"   // skyflatnum, for the sky surfaces
#include "features/surfaces/walltypes.h"   // [rc4l] RENDERWALL_*
#include "features/levelmesh/computation/wallbatch_compute.h"   // [rc4l] ComputeFanTriangleVertex
#include "features/levelmesh/computation/wallglow_compute.h"   // [rc4l] ComputeWallTakesGlow
#include "features/levelmesh/computation/fogboundary_compute.h"   // [rc4l] ComputeFogBoundary, ComputeFogSheetOpening
#include "features/levelmesh/computation/seamless_compute.h"   // [rc4l] r_seamless's splits
#include "features/materials/materials.h"
#include "features/materials/computation/texcoord_compute.h"   // [rc4l] FTexCoordInfo
#include "features/rendersettings/rendersettings.h"   // [rc4l] the render settings it reads
#include "c_dispatch.h"
#include "stats.h"   // cycle_t, to time the invalidation loop
#include "features/telemetry/telemetry.h"   // [Doruk-Aksoy] ZX_ZONE, the rebake's parts
#include "c_cvars.h"
#include "c_console.h"

EXTERN_CVAR(Bool, r_mirrors)
EXTERN_CVAR(Bool, r_seamless)
// [rc4l] Cut a wall at its 3D floor light bands (wallbands_compute), a switch so the banding can be A/B'd.
CVAR(Bool, fua_surface_bands, true, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)
// [rc4l] Print each banded wall the map bake splits: its span, the first boundary and the band that lights its top.
CVAR(Bool, fua_band_log, false, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)
EXTERN_CVAR(Int, r_fogmode)
// [rc4l] Off bakes a scrolled wall or floor again instead of shifting its texture, the old cost, for an A/B in one session.
CVAR(Bool, fua_mesh_rescroll, true, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)
// [Doruk-Aksoy] Off rebuilds a risen or fallen flat instead of lifting it in the shader, the old cost and the pictures' reference.
CVAR(Bool, fua_mesh_liftflats, true, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)
// [Doruk-Aksoy] Off bakes a moved sector's walls again instead of lifting them in the shader, the old cost and the pictures' reference.
CVAR(Bool, fua_mesh_liftwalls, true, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)
// [Doruk-Aksoy] Off keeps a lifted wall lifted once it stops instead of baking it once more, so a paused frame shows the lift itself.
CVAR(Bool, fua_mesh_settle, true, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)

#include "features/surfaces/surfacebuild.h"
#include "features/levelmesh/computation/meshmove_compute.h"	// [Doruk-Aksoy] the walls of what a change moved whole
#include "features/surfaces/computation/wallbands_compute.h"
#include "features/surfaces/computation/ffblocks_compute.h"
#include "features/horizon/computation/horizon_compute.h"
#include "features/sector-glow/sectorglow.h"	// [Doruk-Aksoy] a plane's glow
#include "features/udmf-keys/udmfcolors.h"	// [Doruk-Aksoy] a surface's UDMF colours
#include "features/portals/computation/portals_compute.h"	// [Doruk-Aksoy] ComputeWallShowsPortal

namespace zx { namespace levelmesh {

// [rc4l] Whether the level mesh is kept: off until the backend first draws a level, then on for the session, since the setting it replaced dropped every floor when typed off and on.
static bool g_enabled = false;

bool Enabled() { return g_enabled; }

void Enable()
{
	if (g_enabled) return;
	g_enabled = true;
	InvalidateAll();
}

static TArray<SegCache> g_cache;
// [rc4l] Per-sector fua_dirty as of the last invalidation sweep, and the segs each sector owns.
//
// See InvalidateMovedSectors: a moving sector's geometry has to be dropped from the mesh whether or
// not the BSP happens to walk it, and answering "which segs belong to this sector" by scanning all
// segs every frame would be silly when the mapping never changes.
// [Doruk-Aksoy] Sized for the map with the spare slots features/level-edit adds into, so its first change copies no whole table.
template <class Table>
static void SizeWithRoom(Table &table, int count, int spare)
{
	if (table.Capacity() < unsigned(count + spare)) table.Grow(unsigned(count + spare) - table.Size());
	table.Resize(unsigned(count));
}

static TArray<int>          g_sectorDirty;
// [rc4l] Per-sidedef fua_dirty as of the last sweep, so a switch's new texture reaches the map bake.
static TArray<int>          g_sideDirty;
// [rc4l] Per-sector fua_placement as of the last sweep, so a scrolled floor reaches the map bake.
static TArray<int>          g_sectorPlacement;
static TArray<TArray<int> > g_sectorSegs;
static bool SegOwnsItsSide(int segIndex);
// [Doruk-Aksoy] Walls baked so far that are drawn from a sector g_sectorSegs does not file them under, and which one each was last drawn from.
struct WallsDrawnFrom
{
	TArray<int> segList, from;

	void Reset(int segCount)
	{
		segList.Clear();
		from.Clear();
		from.Resize(segCount);
		for (int i = 0; i < segCount; i++) from[i] = -1;
	}
	void Note(int seg, const sector_t *s)
	{
		if (s == NULL || (unsigned)seg >= from.Size()) return;
		if (from[seg] < 0) segList.Push(seg);
		from[seg] = int(s - sectors);
	}
	template <typename Fn> void ForEach(int s, Fn fn) const
	{
		for (unsigned k = 0; k < segList.Size(); k++)
			if (from[segList[k]] == s) fn(segList[k]);
	}
};
// [Doruk-Aksoy] Polyobject walls by the sector they stand in, their line's own being the control sector.
static WallsDrawnFrom g_polyWalls;
// [Doruk-Aksoy] One-sided line portal windows by the far sector their wall is cut to.
static WallsDrawnFrom g_windowWalls;
// [Doruk-Aksoy] Each sector's look as the map bake drew it (below, with g_lastLook), and its forgetting when a level is set up.
static void KeepBakedLooks();
static void ForgetBakedLooks();
static void ForgetLifts();
static void ForgetOwed();
// [rc4l] Bumped once per level load. A backend that wants to set itself up per level needs to know a
// level happened, and "numsegs changed" is not that -- reloading the same map gives the same count.
static int              g_levelGeneration = 0;

int LevelGeneration() { return g_levelGeneration; }

void AllocForLevel(int numsegs)
{
	g_levelGeneration++;
	// [rc4l] The flats and sprites belong to the level too, and used to outlive it.
	//
	// AllocForLevel resized the WALL cache and left the flat table alone, so after a map change
	// every flat key still named a subsector index from the previous level and still owned a mesh
	// range in an arena that MeshInitForLevel was about to wipe. Anything that read a cached flat
	// afterwards -- the standalone Vulkan frame, or fua_surface_verify -- was reading the old
	// level through pointers the new one had already reused, which took the process down with
	// nothing in the log.
	//
	// Cleared HERE and not in MeshInitForLevel because ClearFlats gives its ranges back to the
	// mesh, and this runs while that mesh is still the one that handed them out.
	// The per-sidedef bake owners belong to the level that is going away.
	extern void ClearSideOwners();
	ClearSideOwners();
	// [Doruk-Aksoy] The last load's looks would make a sector already moved then read as unchanged against this load's bake.
	ForgetBakedLooks();
	zx::levelmesh::ClearFlats();
	zx::levelmesh::ClearSprites();
	ForgetLifts();
	ForgetOwed();
	g_cache.Clear();
	if (numsegs <= 0) return;
	g_cache.Resize(numsegs);
	g_sectorDirty.Clear();
	g_sectorPlacement.Clear();
	g_sectorSegs.Clear();
	g_polyWalls.Reset(numsegs);
	g_windowWalls.Reset(numsegs);
	g_sideDirty.Clear();
	if (numsides > 0)
	{
		SizeWithRoom(g_sideDirty, numsides, leveledit::kSpareSides);
		for (int i = 0; i < numsides; i++) g_sideDirty[i] = sides[i].rcShape;
	}
	if (numsectors > 0)
	{
		SizeWithRoom(g_sectorDirty, numsectors, leveledit::kSpareSectors);
		SizeWithRoom(g_sectorPlacement, numsectors, leveledit::kSpareSectors);
		SizeWithRoom(g_sectorSegs, numsectors, leveledit::kSpareSectors);
		for (int i = 0; i < numsectors; i++)
		{
			g_sectorDirty[i] = sectors[i].rcShape;
			g_sectorPlacement[i] = sectors[i].rcPlacement;
			g_sectorSegs[i].Clear();
		}
		for (int i = 0; i < numsegs; i++)
		{
			// [Doruk-Aksoy] A miniseg, or a seg whose sidedef another seg draws, never bakes, so a moving sector need not ask it to (1054 a frame in ZDCMP2's boss arena).
			if (!SegOwnsItsSide(i)) continue;
			if (segs[i].frontsector != NULL)
				g_sectorSegs[int(segs[i].frontsector - sectors)].Push(i);
			if (segs[i].backsector != NULL && segs[i].backsector != segs[i].frontsector)
				g_sectorSegs[int(segs[i].backsector - sectors)].Push(i);
		}
	}

	for (int i = 0; i < numsegs; i++)
	{
		// Belt and braces with SegCache's constructor: Resize is not guaranteed to construct a
		// recycled slot, and a stale range here corrupts the new level's mesh rather than merely
		// wasting a slot.
		g_cache[i].pieceCount = 0;
		g_cache[i].bakedCount = 0;
		g_cache[i].mapBaked = false;
		g_cache[i].lift = -1;
		for (int k = 0; k < kMaxMapPieces; k++)
		{
			g_cache[i].pieces[k].list = 0;
			g_cache[i].pieces[k].range.offset = 0;
			g_cache[i].pieces[k].range.count = 0;
		}
	}
}

void FreeLevel()
{
	g_cache.Clear();
	ForgetOwed();
	ForgetLifts();
	ForgetWalks();
}

// [rc4l] A wall piece into the mesh, filed under the sidedef it was baked from, since working it out again from where the piece lies picks a neighbour on a narrow wall (WDI14's painting wall).
static void RegisterSegPiece(MeshPiece &mp, const seg_t *seg)
{
	if (seg != NULL && seg->sidedef != NULL) mp.linkId = numsubsectors + int(seg->sidedef - sides);
	MeshRegisterPiece(mp);
}


// [rc4l] One quad per sidedef, not per seg: the derivation draws the whole linedef as GLWall::Process does, so baking each seg of a split line would stack identical coplanar quads.
static TArray<int> g_sideOwner;      // sidedef index -> the one seg that bakes it
// [rc4l] Each sidedef as its owner seg last baked it, so a scroller's offset can move the pieces already baked.
static TArray<zx::levelmesh::SideLook> g_sideBaked;
static TArray<bool> g_sideBakedValid;
// [Doruk-Aksoy] On a level that features/level-edit changes, where a side's line stood when its walls were last baked or moved, between which sectors, and the light its direction gave it.
struct SideStood { WallPoints points; int front = -1, back = -1, contrast = 0; };
static std::vector<SideStood> g_sideStood;

static void BuildSideOwners()
{
	g_sideOwner.Clear();
	if (sides == NULL || numsides <= 0 || segs == NULL) return;
	g_sideOwner.Grow(numsides + leveledit::kSpareSides);
	g_sideOwner.Reserve(numsides);
	for (int i = 0; i < numsides; i++) g_sideOwner[i] = -1;
	for (int i = 0; i < numsegs; i++)
	{
		if (segs[i].sidedef == NULL) continue;
		const int sd = (int)(segs[i].sidedef - sides);
		if (sd < 0 || sd >= numsides) continue;
		if (g_sideOwner[sd] < 0) g_sideOwner[sd] = i;
	}
}

void ClearSideOwners() { g_sideOwner.Clear(); }

int SideOwnerSeg(int side)
{
	if (sides == NULL || side < 0 || side >= numsides) return -1;
	if (g_sideOwner.Size() != (unsigned)numsides) BuildSideOwners();
	return (unsigned)side < g_sideOwner.Size() ? g_sideOwner[side] : -1;
}

bool DerivedPart(const seg_t *seg, int part, zx::surfaces::DerivedWallSpan &d, bool &twoSidedMiddle, bool mirrorFace)
{
	const int type = ComputePartRenderType(part, seg->backsector != NULL);
	twoSidedMiddle = type == RENDERWALL_M2S;
	return type != RENDERWALL_NONE && zx::surfaces::BuildDerivedWallSpan(seg, type, d, mirrorFace);
}

MidTextureBlend LineMidBlend(const line_t *line, zx::materials::MaterialRef mat)
{
	return ComputeMidTextureBlend(FIXED2FLOAT(line->rc.Alpha), (line->rc.flags & ML_ADDTRANS) != 0, zx::materials::MaterialTransparent(mat));
}

bool LineIsMirror(const seg_t *seg)
{
	return ComputeIsMirrorWall(seg->linedef->rc.special, seg->backsector == NULL, r_mirrors);
}

// [rc4l] The heights of the planes meeting at v, from each sector's state as Sel picks it.
template <class Sel> static void VertexHeightsFrom(vertex_t *v)
{
	static TArray<float> planes;
	planes.Resize(v->numsectors * 2);
	for (int i = 0; i < v->numsectors; i++)
	{
		const auto &s = Sel::Of(v->sectors[i]);
		planes[2 * i] = FIXED2FLOAT(s.ceilingplane.ZatPoint(v));
		planes[2 * i + 1] = FIXED2FLOAT(s.floorplane.ZatPoint(v));
	}
	v->numheights = v->numsectors > 0 ? ComputeVertexHeights(&planes[0], v->numsectors * 2, v->heightlist) : 0;
}

void RecalcVertexHeights(vertex_t *v)
{
	VertexHeightsFrom<zx::gamecopy::CopySel>(v);
	v->rcDirty = false;
}

void RecalcLiveVertexHeights(vertex_t *v)
{
	VertexHeightsFrom<zx::gamecopy::LiveSel>(v);
	v->dirty = false;
}

// [rc4l] The level's walls were last baked with r_seamless this way, so a change bakes them again.
static bool g_bakedSeamless = false;
// [rc4l] The light settings the level was last baked under, which a change bakes it again for.
static zx::levelmesh::ShadingEnv g_bakedShading;

// [rc4l] No splits, for a piece GL does not draw through RenderWall's split.
static SeamSplits NoSeams()
{
	SeamSplits s = {};
	s.fracLeft = 0.f;
	s.fracRight = 1.f;
	return s;
}

// [rc4l] Where r_seamless splits a wall on seg over fracLeft..fracRight of its sidedef: its line's end vertices' heights and its sidedef's seg ends, on the edges `takes` and the band flags allow, as RenderWall decides.
static SeamSplits SeamSplitsOf(const seg_t *seg, float fracLeft, float fracRight, bool takes, bool upper, bool lower)
{
	static TArray<float> segX, segY, segFrac;
	SeamSplits s = NoSeams();
	s.fracLeft = fracLeft;
	s.fracRight = fracRight;
	if (!r_seamless || !takes || (seg->sidedef->rc.Flags & WALLF_POLYOBJ)) return s;
	vertex_t *v1 = seg->linedef->v1, *v2 = seg->linedef->v2;
	if (seg->sidedef != seg->linedef->sidedef[0]) { vertex_t *t = v1; v1 = v2; v2 = t; }
	if (v1->rcDirty) RecalcVertexHeights(v1);
	if (v2->rcDirty) RecalcVertexHeights(v2);
	s.leftHeights = v1->heightlist; s.leftCount = v1->numheights;
	s.rightHeights = v2->heightlist; s.rightCount = v2->numheights;
	const side_t *sd = seg->sidedef;
	segX.Clear(); segY.Clear(); segFrac.Clear();
	for (int i = 0; i + 1 < sd->numsegs; i++)
	{
		segX.Push(sd->segs[i]->v2->fx);
		segY.Push(sd->segs[i]->v2->fy);
		segFrac.Push(sd->segs[i]->sidefrac);
	}
	if (segFrac.Size() > 0) { s.segX = &segX[0]; s.segY = &segY[0]; s.segFrac = &segFrac[0]; s.segCount = (int)segFrac.Size(); }
	s.left = fracLeft == 0.f;
	s.right = fracRight == 1.f;
	s.upper = upper;
	s.lower = lower;
	return s;
}

// [rc4l] The most vertices a split fan keeps; more falls back to the four corners.
static const int kMaxSeamFan = 256;

// [rc4l] A wall's fan from its corners (lower left, upper left, upper right, lower right), split as `seams` says, stored into range as triangles.
static bool StoreWallFan(MeshRange &range, const SeamVertex corners[4], const SeamSplits &seams)
{
	static SeamVertex fan[kMaxSeamFan];
	static MeshVertex tris[3 * (kMaxSeamFan - 2)];
	int n = ComputeSeamlessFan(corners, seams, fan, kMaxSeamFan);
	if (n == 0) n = ComputeSeamlessFan(corners, NoSeams(), fan, kMaxSeamFan);
	int w = 0;
	for (int t = 0; t < n - 2; t++)
		for (int c = 0; c < 3; c++)
		{
			const SeamVertex &v = fan[ComputeFanTriangleVertex(n, t, c)];
			tris[w++].Set(v.x, v.z, v.y, v.u, v.v);
		}
	return MeshStore(range, tris, w);
}

bool LineDrawsNoWall(const seg_t *seg)
{
	// [Doruk-Aksoy] Nor a wall copying a sector portal, which the walk draws as a sky wall instead.
	const line_t *l = seg->linedef;
	const bool oneSided = seg->backsector == NULL || !(l->rc.flags & (ML_TWOSIDED | ML_3DMIDTEX));
	return zx::horizon::ComputeIsHorizonLine(l->rc.special) || LineIsMirror(seg) ||
		(!zx::surfaces::IsPortalWindow(seg) && zx::portaltable::ComputeWallShowsPortal(oneSided, l->rc.special, l->rc.portaltransferred));
}

static bool SegOwnsItsSide(int segIndex)
{
	if (segs == NULL || segIndex < 0 || segIndex >= numsegs) return false;
	const side_t *sd = segs[segIndex].sidedef;
	if (sd == NULL) return false;
	// Rebuilt when the table does not match the level's sidedef count, which is what a level change
	// looks like from here. (An earlier version stamped this with level.totaltime -- which changes
	// every tic, so it rebuilt the whole table on every seg of every bake.)
	if (g_sideOwner.Size() != (unsigned)numsides) BuildSideOwners();
	const int idx = (int)(sd - sides);
	if (idx < 0 || (unsigned)idx >= g_sideOwner.Size()) return false;
	return g_sideOwner[idx] == segIndex;
}


// [rc4l] Where the 3D floor faces live, above the parts. A sidedef with more slabs than this keeps
// as many as fit, which is a missing face on one wall rather than a wrong one everywhere.
static const int kFFSlot0 = 3 * kBandsPerPart;
static_assert(kSideTop == side_t::top && kSideMid == side_t::mid && kSideBottom == side_t::bottom, "[Doruk-Aksoy] the compute's side parts are side_t's");
// [rc4l] The last slot holds the fog boundary sheet, so the slabs take the rest.
static const int kFogSheetSlot = kMaxMapPieces - 1;
static const int kMaxFFBlocks = kFogSheetSlot - kFFSlot0;


// [rc4l] An engine plane in map units for the pure band helpers; reading one through FLOAT2FIXED's ints once took the double ZatPoint and lost a factor of 65536.
static zx::levelmesh::BandPlane ToBandPlane(const secplane_core_t &p)
{
	return zx::levelmesh::ComputeBandPlaneFromFixed((double)p.a, (double)p.b, (double)p.ic, (double)p.d);
}

// [rc4l] Where each light band ends at a wall's two ends: band i is bounded below by light i+1.
static void BandBottoms(const TArray<lightlist_t> &lights, int nLights, float x1, float y1, float x2, float y2,
	float out[][2])
{
	for (int i = 0; i + 1 < nLights; i++)
		zx::levelmesh::ComputeBandBottomAtEnds(ToBandPlane(lights[i + 1].plane), x1, y1, x2, y2, out[i]);
}

// [rc4l] The light list seg's bands are lit from and how many of its entries they take, at most kBandsPerPart.
static int BandLights(const seg_t *seg, const TArray<lightlist_t> *&lights)
{
	const sector_t *front = zx::surfaces::WallFront(seg);
	lights = (front != NULL && front->e != NULL) ? &front->e->rcXFloor.lightlist : NULL;
	const int n = (fua_surface_bands && lights != NULL) ? (int)lights->Size() : 0;
	return n > kBandsPerPart ? kBandsPerPart : n;
}

// [rc4l] Put3DWall's rule for a band lit by `ll`: its level unless it points back at the wall's own sector, and then the wall's.
static int BandLightLevel(const lightlist_t &ll, const seg_t *seg, int wallLevel)
{
	return ll.p_lightlevel != &seg->sidedef->sector->rc.lightlevel ? gl_ClampLight(*ll.p_lightlevel) : wallLevel;
}

int DerivedPartBands(const seg_t *seg, const zx::surfaces::DerivedWallSpan &d, const zx::surfaces::DerivedWallLight &dl, PartBand *out)
{
	const TArray<lightlist_t> *lights;
	const int nLights = BandLights(seg, lights);
	float bandBottom[kBandsPerPart][2];
	if (nLights > 1) BandBottoms(*lights, nLights, d.x1, d.y1, d.x2, d.y2, bandBottom);
	zx::surfaces::WallBand bands[kBandsPerPart];
	const int n = zx::surfaces::ComputeWallBands(d.ztop, d.zbottom, bandBottom, nLights, bands, kBandsPerPart);
	if (fua_band_log && nLights > 1)
		Printf("bands seg %d: wall %.1f..%.1f, %d lights, first boundary %.1f, %d bands, first lit by %d\n",
			int(seg - segs), d.ztop[0], d.zbottom[0], nLights, bandBottom[0][0], n, n > 0 ? bands[0].lightIndex : -1);
	for (int bi = 0; bi < n; bi++)
	{
		PartBand &b = out[bi];
		b.band = bands[bi];
		b.lightLevel = dl.lightLevel;
		b.lightFrom = NULL;
		b.lightEntry = -1;
		// [rc4l] Put3DWall's rule: the level is the band's unless it points back at the wall's own sector, and the colour is the band's whenever the piece is one.
		if (!bands[bi].ownLight && bands[bi].lightIndex < nLights)
		{
			const lightlist_t &ll = (*lights)[bands[bi].lightIndex];
			b.lightLevel = BandLightLevel(ll, seg, dl.lightLevel);
			b.lightFrom = ll.extra_colormap;
			b.lightEntry = bands[bi].lightIndex;
		}
	}
	return n;
}

// A 3D floor plane evaluated at the wall's two ends, the way GLWall::GetPlanePos does it.
static void PlaneAt(const F3DFloor::planeref &pr, float x0, float y0, float x1, float y1, float *out)
{
	const secplane_t *p = pr.plane;
	if (p->a | p->b)
	{
		out[0] = zx::levelmesh::ComputeBandPlaneZ(ToBandPlane(*p), x0, y0);
		out[1] = zx::levelmesh::ComputeBandPlaneZ(ToBandPlane(*p), x1, y1);
	}
	else if (pr.isceiling == sector_t::ceiling) out[0] = out[1] = FIXED2FLOAT(p->d);
	else                                        out[0] = out[1] = FIXED2FLOAT(-p->d);
}

// [rc4l] A slab as the block walk sees it along this span: where it sits at both ends, which way it draws sides, and its clip kind.
static void ToFFRover(F3DFloor *rover, float x0, float y0, float x1, float y1, zx::surfaces::FFRover &r)
{
	PlaneAt(rover->top, x0, y0, x1, y1, r.top);
	PlaneAt(rover->bottom, x0, y0, x1, y1, r.bottom);
	r.renderSides = (rover->flags & FF_RENDERSIDES) != 0;
	r.invertSides = (rover->flags & FF_INVERTSIDES) != 0;
	r.allSides = (rover->flags & FF_ALLSIDES) != 0;
	r.kind = rover->flags & (FF_SWIMMABLE | FF_TRANSLUCENT);
}

side_t *FFControlSide(const F3DFloor *rover) { return rover->master != NULL ? rover->master->sidedef[0] : NULL; }

// [Doruk-Aksoy] A sector's slabs that exist, as the block walk sees them along a span, with each one's engine slab in roverOf; how many, at most `max`.
static int CollectFFRovers(const sector_t *sec, float x0, float y0, float x1, float y1, int max, zx::surfaces::FFRover *out, F3DFloor **roverOf)
{
	int n = 0;
	if (sec->e == NULL) return 0;
	const TArray<F3DFloor *> &ff = sec->e->rcXFloor.ffloors;
	for (unsigned k = 0; k < ff.Size() && n < max; k++)
	{
		F3DFloor *rover = ff[k];
		if (rover == NULL || !(rover->flags & FF_EXISTS)) continue;
		ToFFRover(rover, x0, y0, x1, y1, out[n]);
		roverOf[n++] = rover;
	}
	return n;
}

// [Doruk-Aksoy] Whether a sector has any 3D floor.
static bool HasFFloors(const sector_t *sec) { return sec->e != NULL && sec->e->rcXFloor.ffloors.Size() != 0; }

bool FFFaceTexture(const seg_t *seg, const F3DFloor *rover, FTextureID &texid, int &texpos)
{
	const side_t *mastersd = FFControlSide(rover);
	if (rover->flags & FF_UPPERTEXTURE)      { texid = seg->sidedef->rc.GetTexture(side_t::top);    texpos = side_t::top; }
	else if (rover->flags & FF_LOWERTEXTURE) { texid = seg->sidedef->rc.GetTexture(side_t::bottom); texpos = side_t::bottom; }
	else if (mastersd != NULL)               { texid = mastersd->rc.GetTexture(side_t::mid);        texpos = side_t::mid; }
	else return false;
	return true;
}

int DerivedFFFaces(const seg_t *seg, const zx::surfaces::DerivedWallLight &dl, FFFace *out, int max)
{
	if (seg->backsector == NULL || seg->frontsector == NULL) return 0;
	// [Doruk-Aksoy] A polyobject's two-sided wall stands between its host and itself, which has no slab faces.
	if (seg->sidedef->rc.Flags & WALLF_POLYOBJ) return 0;
	// [Doruk-Aksoy] Nor has a line portal's window, for which HWWall::Process skips DoFFloorBlocks.
	if (zx::surfaces::IsPortalWindow(seg)) return 0;
	if (!HasFFloors(seg->backsector) && !HasFFloors(seg->frontsector)) return 0;
	// [Doruk-Aksoy] UZDoom draws a line not marked two-sided as a plain wall, which no slab puts a face on.
	if (!(seg->linedef->rc.flags & (ML_TWOSIDED | ML_3DMIDTEX))) return 0;
	if (max > kMaxFFFaces) max = kMaxFFFaces;

	// [rc4l] The span to cut is the OPENING, not the middle texture's.
	//
	// Asking BuildDerivedWallSpan for the middle looked tidy and gated the whole thing on the
	// sidedef having a midtexture -- which most two-sided lines with a 3D floor behind them do
	// not, so 32 sectors' worth of slabs produced three faces. DoFFloorBlocks takes the gap
	// between the planes instead: the lower of the two ceilings and the higher of the two floors,
	// each decided at BOTH ends together.
	struct { float x1, y1, x2, y2; float ztop[2]; float zbottom[2]; } mid;
	const vertex_t *lv1 = seg->linedef->v1, *lv2 = seg->linedef->v2;
	if (seg->sidedef != seg->linedef->sidedef[0]) { lv1 = seg->linedef->v2; lv2 = seg->linedef->v1; }
	mid.x1 = FIXED2FLOAT(lv1->rc.x); mid.y1 = FIXED2FLOAT(lv1->rc.y);   // [rc4l] the copy's, which a polyobject's blend moves
	mid.x2 = FIXED2FLOAT(lv2->rc.x); mid.y2 = FIXED2FLOAT(lv2->rc.y);
	const sector_t *fs = seg->frontsector, *bs = seg->backsector;
	float fch[2], bch[2], ffh[2], bfh[2];
	fch[0] = FIXED2FLOAT(fs->rc.ceilingplane.ZatPoint(lv1)); fch[1] = FIXED2FLOAT(fs->rc.ceilingplane.ZatPoint(lv2));
	bch[0] = FIXED2FLOAT(bs->rc.ceilingplane.ZatPoint(lv1)); bch[1] = FIXED2FLOAT(bs->rc.ceilingplane.ZatPoint(lv2));
	ffh[0] = FIXED2FLOAT(fs->rc.floorplane.ZatPoint(lv1));   ffh[1] = FIXED2FLOAT(fs->rc.floorplane.ZatPoint(lv2));
	bfh[0] = FIXED2FLOAT(bs->rc.floorplane.ZatPoint(lv1));   bfh[1] = FIXED2FLOAT(bs->rc.floorplane.ZatPoint(lv2));
	if (fch[0] < bch[0] && fch[1] < bch[1]) { mid.ztop[0] = fch[0]; mid.ztop[1] = fch[1]; }
	else                                    { mid.ztop[0] = bch[0]; mid.ztop[1] = bch[1]; }
	if (ffh[0] > bfh[0] && ffh[1] > bfh[1]) { mid.zbottom[0] = ffh[0]; mid.zbottom[1] = ffh[1]; }
	else                                    { mid.zbottom[0] = bfh[0]; mid.zbottom[1] = bfh[1]; }

	// [rc4l] Where the front sector's light bands end along THIS span.
	//
	// BuildFFBlock finishes with SplitWall, so a 3D floor's face is cut by the front
	// sector's light list exactly as an ordinary wall part is. Skipping that is what turned
	// dbab04's blue light strip grey: the geometry and the texture were already right and
	// only the colormap was the sector's instead of the band's.
	const TArray<lightlist_t> *lights = NULL;
	const int nLights = BandLights(seg, lights);
	float ffBandBottom[kBandsPerPart][2];
	if (nLights > 1) BandBottoms(*lights, nLights, mid.x1, mid.y1, mid.x2, mid.y2, ffBandBottom);

	// [rc4l] A fog slab DOES draw -- it just draws no texture: BuildFFBlock turns it into a flat
	// translucent panel of the light's fade colour, which on dbab04 is a blue water band.
	zx::surfaces::FFRover rovers[kMaxFFFaces];
	F3DFloor *roverOf[kMaxFFFaces];
	const int nr = CollectFFRovers(bs, mid.x1, mid.y1, mid.x2, mid.y2, max, rovers, roverOf);

	// [rc4l] This side's own slabs, which take away the water a neighbour's water would wall off, as GL's ClipFFloors does.
	// [Doruk-Aksoy] And which draw their inward faces where nothing of the neighbour's stands, as its InverseFloors does.
	zx::surfaces::FFRover nearRovers[kMaxFFFaces];
	F3DFloor *nearRoverOf[kMaxFFFaces];
	const int nn = CollectFFRovers(fs, mid.x1, mid.y1, mid.x2, mid.y2, max, nearRovers, nearRoverOf);

	zx::surfaces::FFBlock blocks[kMaxFFFaces];
	const int nb = zx::surfaces::ComputeFFBlocks(mid.ztop, mid.zbottom, rovers, nr, blocks, max, nearRovers, nn);
	for (int bi = 0; bi < nb; bi++)
	{
		const zx::surfaces::FFBlock &blk = blocks[bi];
		FFFace &f = out[bi];
		f.x1 = mid.x1; f.y1 = mid.y1; f.x2 = mid.x2; f.y2 = mid.y2;
		for (int e = 0; e < 2; e++) { f.top[e] = blk.top[e]; f.bottom[e] = blk.bottom[e]; }
		f.rover = blk.inner ? nearRoverOf[blk.rover] : roverOf[blk.rover];
		f.inner = blk.inner;
		// A slab's own planes are usually the light boundaries, so the block lands inside
		// one band -- and where it straddles, its first piece takes the band SplitWall
		// would have given it.
		f.light = dl.lightLevel;
		f.lightFrom = NULL;
		f.lightIndex = -1;
		zx::surfaces::WallBand bb[kBandsPerPart];
		const int nbb = zx::surfaces::ComputeWallBands(blk.top, blk.bottom, ffBandBottom, nLights, bb, kBandsPerPart);
		if (nbb > 0 && !bb[0].ownLight && bb[0].lightIndex < nLights)
		{
			const lightlist_t &ll = (*lights)[bb[0].lightIndex];
			f.lightIndex = bb[0].lightIndex;
			if (ll.p_lightlevel != &seg->sidedef->sector->rc.lightlevel) f.light = gl_ClampLight(*ll.p_lightlevel);
			f.lightFrom = ll.extra_colormap;
		}
	}
	return nb;
}


// Why a reshade handed the seg back to the full bake, so the fallback rate is explainable.
static int g_reshadeFF = 0, g_reshadeNoLight = 0, g_reshadeNotOwner = 0, g_reshadeNoPiece = 0;

// [rc4l] Re-light a seg WITHOUT re-deriving it. Returns pieces repainted, or -1 if it declined.
//
// The case this exists for is a sector whose light changed and whose planes did not -- three
// quarters of all invalidations on a live level, because Doom's light effects run every tic and
// sector_t bumps fua_dirty for a flicker exactly as it does for a lift. BakeSegFromMap answered
// those by working the wall out from the map again: spans, UVs, band splits, materials, six
// vertices per band, all to arrive at the same geometry it already had and one different light.
//
// If the planes did not move, the band structure cannot have changed -- band boundaries are 3D-floor
// plane heights. So the only thing to redo is each band's light and the CaptureShading that follows
// it, and the rest can be read back off the piece the last bake registered.
//
// It declines rather than guesses whenever it is not certain the geometry is untouched: a seg it
// never baked, one carrying 3D-floor pieces (whose light comes from an F3DFloor, not the band list),
// or one whose stored piece has gone. The caller falls back to the full bake, which is always right.
// [rc4l] A plane as GL hands it to the glow shader: a, b, 1/c and d.
static void GlowPlaneOf(const secplane_core_t &p, float out[4])
{
	out[0] = FIXED2FLOAT(p.a); out[1] = FIXED2FLOAT(p.b); out[2] = FIXED2FLOAT(p.ic); out[3] = FIXED2FLOAT(p.d);
}

// [rc4l] GLWall::CheckGlowing for a baked wall: its sector's glowing ceiling and floor, unless the wall is drawn fullbright, with the planes the shader measures the glow from.
static void BakeWallGlow(MeshPiece &mp, sector_t *sec, int lightLevel, unsigned lightColor)
{
	for (int i = 0; i < 4; i++) mp.glowTop[i] = mp.glowBottom[i] = 0.f;
	if (sec == NULL || !zx::levelmesh::ComputeWallTakesGlow(lightColor, lightLevel)) return;
	// [Doruk-Aksoy] features/sector-glow: each plane's own glow over its flat's.
	const zx::sectorglow::Glow top = zx::sectorglow::PlaneGlowOf(sec->rc, sector_t::ceiling);
	const zx::sectorglow::Glow bottom = zx::sectorglow::PlaneGlowOf(sec->rc, sector_t::floor);
	if (top.on) { mp.glowTop[0] = top.r; mp.glowTop[1] = top.g; mp.glowTop[2] = top.b; mp.glowTop[3] = top.height; }
	if (bottom.on) { mp.glowBottom[0] = bottom.r; mp.glowBottom[1] = bottom.g; mp.glowBottom[2] = bottom.b; mp.glowBottom[3] = bottom.height; }
	GlowPlaneOf(sec->rc.ceilingplane, mp.glowTopPlane);
	GlowPlaneOf(sec->rc.floorplane, mp.glowBottomPlane);
}

// [Doruk-Aksoy] features/udmf-keys: uzdoom@a8e7a7c9c9f6cd372a32ff5cf45ca6b55b24a73d HWWall::RenderTexturedWall's colours for sidedef part `which`, its own keys over its front sector's, with the gradient's planes in the piece's flood terms (a wall with colours is never a flood piece).
static void BakeWallColors(MeshPiece &mp, const seg_t *seg, int which)
{
	using namespace zx::udmfkeys;
	if (seg->frontsector == NULL) return;
	const SideColorKeys *own = seg->sidedef != NULL ? SideColorKeysOf(seg->sidedef->Index) : NULL;
	if (own == NULL && !AnySectorColors()) return;
	sector_t transfer;
	// [Doruk-Aksoy] A polyobject's wall takes its colours from the sector it stands in, as its glow and light do.
	const sector_t *front = zx::fakeflat::TransferSector(zx::surfaces::WallFront(seg), &transfer, false);
	const unsigned held[2] = { SectorSpecialColor(front, kColorWallTop), SectorSpecialColor(front, kColorWallBottom) };
	const WallColors w = ComputeWallColors(held, SectorAdditiveColor(front, kColorWallTop), own != NULL ? &own->part[which] : NULL);
	if (!zx::levelmesh::CaptureSurfaceColors(w.colors, mp.tint) || w.colors.top == w.colors.bottom) return;
	sector_t backTransfer;
	const sector_t *back = w.clamp && seg->backsector != NULL ? zx::fakeflat::TransferSector(seg->backsector, &backTransfer, true) : NULL;
	const secplane_core_t *planes[kGradientPlanes] = { &front->rc.ceilingplane, &front->rc.floorplane,
		back != NULL ? &back->rc.ceilingplane : NULL, back != NULL ? &back->rc.floorplane : NULL };
	int pick[2];
	ComputeGradientPlanes(which, back != NULL, pick);
	for (int i = 0; i < 2; i++)
	{
		float glow[4];
		GlowPlaneOf(*planes[pick[i]], glow);
		ComputePlaneHeightTerms(glow, mp.floodUV + 3 * i);
	}
}

// [rc4l] Where a wall's own light comes from for the sector light table, its front sector and sidedef, unless a height transfer lights it by where the view is or its texture is fullbright.
// [Doruk-Aksoy] `which` is the sidedef part the piece draws, whose UDMF light_<part> goes into the side's light the table adds.
static zx::levelmesh::SectorLightRef WallLightGuess(const seg_t *seg, int which, zx::materials::MaterialRef material)
{
	zx::levelmesh::SectorLightRef r;
	if (seg == NULL || seg->frontsector == NULL || seg->sidedef == NULL) return r;
	sector_t transfer;
	sector_t *const front = zx::surfaces::WallFront(seg);
	if (zx::fakeflat::TransferSector(front, &transfer, false) != front || zx::materials::MaterialIsFullbright(material)) return r;
	const side_t *side = seg->sidedef;
	r.sector = (int)(front - sectors);
	r.kind = zx::levelmesh::kSectorLitWall;
	side->GetRcPartLight(which, r.sideLight, r.sideAbsolute);
	r.sideLightFog = (side->rc.Flags & WALLF_LIGHT_FOG) != 0;
	side->GetRcLightLevel(false, 0, which, false, &r.contrast);
	return r;
}

static bool SegFogBoundary(const seg_t *seg);

static int ReshadeSegFromMap(int segIndex)
{
	if (!g_enabled) return -1;
	if (segIndex < 0 || (unsigned)segIndex >= g_cache.Size()) return -1;
	if (segs == NULL || segIndex >= numsegs) return -1;
	const seg_t *seg = &segs[segIndex];
	if (seg->sidedef == NULL || seg->linedef == NULL || seg->frontsector == NULL) return -1;


	SegCache &sc = g_cache[segIndex];
	if (sc.hasOwnLitPiece) { g_reshadeFF++; return -1; }   // [rc4l] its light is not in bandLight
	if (SegFogBoundary(seg)) return -1;   // [MGOOOOOO] a fade given since the bake owes it a sheet no piece of it holds

	zx::surfaces::DerivedWallLight lights3[kSideParts];
	FColormap cmFrom;
	// [rc4l] Owner first, since it is a table lookup and the light is not, and about 140 segs a tic on AOW03 are not owners.
	if (!SegOwnsItsSide(segIndex)) { g_reshadeNotOwner++; return -1; }
	if (!zx::surfaces::BuildDerivedWallLights(seg, lights3, cmFrom)) { g_reshadeNoLight++; return -1; }

	const TArray<lightlist_t> *lights;
	const int nLights = BandLights(seg, lights);

	int done = 0;
	for (int slot = 0; slot < kMaxMapPieces; slot++)
	{
		const MeshRange &range = sc.pieces[slot].range;
		if (range.count == 0) continue;
		const zx::levelmesh::MeshPiece *had = zx::levelmesh::MeshFindPiece(range.offset);
		if (had == NULL || had->range.count == 0) { g_reshadeNoPiece++; return -1; }

		// The band's light, by the same rule the bake uses -- see the band loop.
		const int which = ComputeSlotSide(slot, kBandsPerPart, kFFSlot0);
		const int colorSide = ComputeSlotSide(slot, kBandsPerPart, kFFSlot0, kSideMid);
		const zx::surfaces::DerivedWallLight &dl = lights3[which];
		int lightLevel = dl.lightLevel;
		FColormap cm;
		cm = cmFrom;
		const int li = sc.bandLight[slot];
		const bool band = li >= 0 && li < nLights;
		if (band)
		{
			const lightlist_t &ll = (*lights)[li];
			lightLevel = BandLightLevel(ll, seg, lightLevel);
			cm.CopyLightColor(ll.extra_colormap);
		}

		// Everything that is not light comes back off the registered piece, which is the point.
		zx::levelmesh::MeshPiece mp = *had;
		const void *savedBase = mp.baseTex;
		const float nx = mp.normX, ny = mp.normY, nz = mp.normZ;
		// A translucent 3D-floor slab carries its own alpha and blend mode, set after the bake's
		// CaptureShading. Re-running it would hand them back their opaque defaults and the slab would
		// turn solid, so they are preserved here exactly as the base texture and normal are.
		const float savedAlpha = mp.alpha;
		const int   savedBlend = mp.blendMode;
		zx::levelmesh::CaptureLevelShadingFrom(lightLevel, dl.relLight + getExtraLight(), cm, mp, false,
			band ? zx::levelmesh::SectorLightRef() : WallLightGuess(seg, which, mp.material));
		BakeWallGlow(mp, zx::surfaces::WallFront(seg), lightLevel, cm.LightColor.d);
		BakeWallColors(mp, seg, colorSide);
		// AFTER CaptureShading, which clears baseTex and resets alpha and blend mode on the way past.
		mp.baseTex    = savedBase;
		mp.alpha      = savedAlpha;
		mp.blendMode  = savedBlend;
		mp.lightLevel = lightLevel;
		mp.lightColor = cm.LightColor.d;
		mp.fadeColor  = cm.FadeColor.d;
		mp.normX = nx; mp.normY = ny; mp.normZ = nz;
		RegisterSegPiece(mp, seg);
		done++;
	}
	return done;
}

// [rc4l] One flooded gap: the wall quad, textured per fragment from the back plane and lit by DrawFloodedPlane's rule (that sector's plane light and colormap, extra light only).
static bool BakeFloodPiece(MeshRange &range, const zx::surfaces::DerivedWallSpan &d)
{
	// [rc4l] DrawFloodedPlane draws no RenderWall fan, so it takes no seams.
	const SeamVertex corners[4] = { { d.x1, d.y1, d.zbottom[0], d.uLeft, d.vBottom[0] }, { d.x1, d.y1, d.ztop[0], d.uLeft, d.vTop[0] },
		{ d.x2, d.y2, d.ztop[1], d.uRight, d.vTop[1] }, { d.x2, d.y2, d.zbottom[1], d.uRight, d.vBottom[1] } };
	if (!StoreWallFan(range, corners, NoSeams())) { MeshSquash(range); return false; }

	const sector_t *sec = d.floodSector;
	const void *mat = d.material;
	FColormap cm;
	cm.FromSector(sec->rc);
	int lightLevel = d.floodCeiling ? sec->rc.GetCeilingLight() : sec->rc.GetFloorLight();
	if (lightLevel < 0) lightLevel = -lightLevel;   // [rc4l] DrawFloodedPlane takes abs() of it
	ApplyFullbright(mat, cm, lightLevel);
	MeshPiece mp;
	mp.range = range;
	mp.material = d.material;
	zx::levelmesh::CaptureLevelShading(lightLevel, getExtraLight(), cm, mp, false);
	// [rc4l] After CaptureShading, which resets what it does not decide.
	mp.baseTex = d.baseTex;
	mp.lightLevel = lightLevel;
	mp.lightColor = cm.LightColor.d;
	mp.fadeColor = cm.FadeColor.d;
	mp.flood = true;
	mp.floodZ = d.floodZ;
	for (int i = 0; i < 6; i++) mp.floodUV[i] = d.floodUV[i];
	MeshRegisterPiece(mp);
	return true;
}

static int g_sidesRescrolled = 0;

// [rc4l] A sidedef's parts (top, mid, bottom) as SideLook keeps them.
static zx::levelmesh::SideLook SideLookOf(const side_t &sd)
{
	zx::levelmesh::SideLook l;
	for (int p = 0; p < 3; p++)
	{
		l.tex[p] = sd.rc.GetTexture(p).GetIndex();
		l.xoff[p] = sd.rc.GetTextureXOffset(p).Raw();
		l.yoff[p] = sd.rc.GetTextureYOffset(p).Raw();
		l.xscale[p] = sd.rc.GetTextureXScale(p).Raw();
		l.yscale[p] = sd.rc.GetTextureYScale(p).Raw();
	}
	l.light = sd.rc.Light;
	l.flags = sd.rc.Flags;
	return l;
}

// [Doruk-Aksoy] Where seg's line stands, its sidedef's start first.
static SideStood SideStandsAt(const seg_t *seg)
{
	const line_t &line = *seg->linedef;
	const bool front = seg->sidedef == line.sidedef[0];
	const vertex_t &a = front ? *line.v1 : *line.v2, &b = front ? *line.v2 : *line.v1;
	const side_t &side = *seg->sidedef;
	SideStood s;
	s.points.Add(FIXED2FLOAT(a.rc.x), FIXED2FLOAT(a.rc.y), 0.f);
	s.points.Add(FIXED2FLOAT(b.rc.x), FIXED2FLOAT(b.rc.y), 1.f);
	for (int i = 0; r_seamless && i + 1 < side.numsegs; i++) s.points.Add(side.segs[i]->v2->fx, side.segs[i]->v2->fy, side.segs[i]->sidefrac);
	s.front = seg->frontsector != NULL ? int(seg->frontsector - sectors) : -1;
	s.back = seg->backsector != NULL ? int(seg->backsector - sectors) : -1;
	seg->sidedef->GetRcLightLevel(false, 0, side_t::mid, false, &s.contrast);
	return s;
}

// [rc4l] The look a sidedef's walls were just baked with, so a later scroll is measured from it.
static void RecordSideBaked(int sideIndex)
{
	if (sides == NULL || sideIndex < 0 || sideIndex >= numsides) return;
	if (g_sideBaked.Size() != (unsigned)numsides)
	{
		SizeWithRoom(g_sideBaked, numsides, leveledit::kSpareSides);
		SizeWithRoom(g_sideBakedValid, numsides, leveledit::kSpareSides);
		for (int i = 0; i < numsides; i++) g_sideBakedValid[i] = false;
	}
	g_sideBaked[sideIndex] = SideLookOf(sides[sideIndex]);
	g_sideBakedValid[sideIndex] = true;
}

// [rc4l] Shift the pieces a sidedef's owner seg baked by how far its offsets moved since, true when that was all it needed; anything else (a gap fill, a 3D floor's light, a two-sided middle moving up or down) is baked again.
static bool RescrollSide(int sideIndex)
{
	if (!fua_mesh_rescroll || (unsigned)sideIndex >= g_sideBakedValid.Size() || !g_sideBakedValid[sideIndex]) return false;
	if ((unsigned)sideIndex >= g_sideOwner.Size()) return false;
	const int segIndex = g_sideOwner[sideIndex];
	if (segIndex < 0 || (unsigned)segIndex >= g_cache.Size()) return false;
	SegCache &sc = g_cache[segIndex];
	if (!sc.mapBaked || sc.hasOwnLitPiece) return false;
	const side_t &sd = sides[sideIndex];
	const zx::levelmesh::SideLook now = SideLookOf(sd);
	const zx::levelmesh::SideLook &baked = g_sideBaked[sideIndex];
	// [rc4l] Only a pure offset change scrolls in place; anything else, and a dirty side that looks unchanged, takes the bake it always took.
	if (zx::levelmesh::ComputeSideChange(baked, now) != zx::levelmesh::kSideScrolled) return false;

	// [rc4l] The parts in BakeSegFromMap's slot order, and the sidedef part each one draws.
	static const int kPartTexpos[3] = { side_t::top, side_t::bottom, side_t::mid };
	float du[3] = { 0.f, 0.f, 0.f }, dv[3] = { 0.f, 0.f, 0.f };
	for (int part = 0; part < 3; part++)
	{
		const int tp = kPartTexpos[part];
		const void *base = TexMan.ByIndex(sd.rc.GetTexture(tp).GetIndex());
		for (int k = 0; k < kBandsPerPart; k++)
		{
			const MeshRange &r = sc.pieces[part * kBandsPerPart + k].range;
			if (r.count == 0) continue;
			const MeshPiece *p = MeshFindPiece(r.offset);
			if (p == NULL || p->baseTex != base) return false;   // [rc4l] a gap filled with another texture
		}
		if (baked.xoff[tp] == now.xoff[tp] && baked.yoff[tp] == now.yoff[tp]) continue;
		const void *mat = zx::materials::MaterialForTextureId(sd.rc.GetTexture(tp));
		if (mat == NULL) return false;
		FTexCoordInfo tci;
		zx::materials::MaterialTexCoordInfo(mat, &tci, sd.rc.GetTextureXScale(tp), sd.rc.GetTextureYScale(tp));
		if (tci.mRenderHeight == 0) return false;
		du[part] = tci.FloatToTexU(FIXED2FLOAT(tci.TextureOffset(fixed_t::FromRaw(now.xoff[tp]))))
			- tci.FloatToTexU(FIXED2FLOAT(tci.TextureOffset(fixed_t::FromRaw(baked.xoff[tp]))));
		dv[part] = (FIXED2FLOAT(tci.RowOffset(fixed_t::FromRaw(now.yoff[tp])))
			- FIXED2FLOAT(tci.RowOffset(fixed_t::FromRaw(baked.yoff[tp])))) / (float)tci.mRenderHeight;
		// [rc4l] A two-sided middle is cut to its texture's height, so moving it up or down moves its quad.
		if (part == 2 && segs[segIndex].backsector != NULL && dv[part] != 0.f) return false;
		if (!zx::levelmesh::ComputeScrollInRange(du[part], dv[part])) return false;
	}
	for (int part = 0; part < 3; part++)
		for (int k = 0; k < kBandsPerPart; k++)
		{
			const MeshRange &r = sc.pieces[part * kBandsPerPart + k].range;
			if (r.count == 0) continue;
			MeshPiece moved = *MeshFindPiece(r.offset);
			moved.scrollU = du[part];
			moved.scrollV = dv[part];
			MeshRegisterPiece(moved);
		}
	return true;
}

// [rc4l] Whether a missing upper or lower: no texture, or the null one.
static bool PartMissing(const side_t *side, int part)
{
	FTexture *tex = TexMan(side->rc.GetTexture(part));
	return tex == NULL || tex->UseType == FTexture::TEX_Null;
}

// [rc4l] GL's fog boundary sheet on a line from a fogged sector into a clear one (gl_CheckFog), over the opening DoMidTexture gives it: one translucent piece the shader paints in the fog's colour at its density.
// [rc4l] Whether seg runs from a fogged sector into a clear one, where GL draws a fog boundary sheet (gl_CheckFog).
static bool SegFogBoundary(const seg_t *seg)
{
	const sector_t *front = seg->frontsector, *back = seg->backsector;
	if (back == NULL || (seg->sidedef->rc.Flags & WALLF_POLYOBJ) || zx::surfaces::IsPortalWindow(seg)) return false;
	const zx::levelmesh::FogRules rules = { outsidefogdensity, outsidefogcolor.d, fogdensity, (glset.lightmode & 4) != 0 };
	const zx::levelmesh::FogSide fs = { front->rc.ColorMap->Fade.d & 0xffffff, front->rc.lightlevel };
	const zx::levelmesh::FogSide bs = { back->rc.ColorMap->Fade.d & 0xffffff, back->rc.lightlevel };
	return zx::levelmesh::ComputeFogBoundary(fs, bs, rules, front == back);
}

static bool BakeFogSheet(const seg_t *seg, MeshRange &range, const zx::surfaces::DerivedWallLight &dl, const FColormap &cmFrom)
{
	if (!SegFogBoundary(seg)) return false;
	sector_t *front = seg->frontsector, *back = seg->backsector;

	// [rc4l] The whole linedef, in the order its side is drawn, as GLWall::Process takes an ordinary wall.
	const line_t *line = seg->linedef;
	const bool frontSide = seg->sidedef == line->sidedef[0];
	const vertex_t *va = frontSide ? line->v1 : line->v2, *vb = frontSide ? line->v2 : line->v1;
	const float x1 = FIXED2FLOAT(va->rc.x), y1 = FIXED2FLOAT(va->rc.y), x2 = FIXED2FLOAT(vb->rc.x), y2 = FIXED2FLOAT(vb->rc.y);   // [rc4l] the copy's
	zx::levelmesh::MidOpeningIn in;
	zx::levelmesh::ComputeBandBottomAtEnds(ToBandPlane(front->rc.ceilingplane), x1, y1, x2, y2, in.frontCeiling);
	zx::levelmesh::ComputeBandBottomAtEnds(ToBandPlane(front->rc.floorplane), x1, y1, x2, y2, in.frontFloor);
	zx::levelmesh::ComputeBandBottomAtEnds(ToBandPlane(back->rc.ceilingplane), x1, y1, x2, y2, in.backCeiling);
	zx::levelmesh::ComputeBandBottomAtEnds(ToBandPlane(back->rc.floorplane), x1, y1, x2, y2, in.backFloor);
	in.upperMissing = PartMissing(seg->sidedef, side_t::top);
	in.lowerMissing = PartMissing(seg->sidedef, side_t::bottom);
	in.frontCeilingSky = front->rc.GetTexture(sector_t::ceiling) == skyflatnum;
	in.backCeilingSky = back->rc.GetTexture(sector_t::ceiling) == skyflatnum;
	float top[2], bottom[2];
	if (!zx::levelmesh::ComputeFogSheetOpening(in, top, bottom)) return false;

	// [rc4l] Split at its ends only, since GL flags the sheet GLWF_NOSPLITUPPER and GLWF_NOSPLITLOWER.
	const SeamVertex corners[4] = { { x1, y1, bottom[0], 0.f, 0.f }, { x1, y1, top[0], 0.f, 0.f },
		{ x2, y2, top[1], 0.f, 0.f }, { x2, y2, bottom[1], 0.f, 0.f } };
	if (!StoreWallFan(range, corners, SeamSplitsOf(seg, 0.f, 1.f, true, false, false))) return false;

	MeshPiece mp;
	mp.range = range;
	mp.material = NULL;
	FColormap cm;
	cm = cmFrom;
	// [rc4l] RenderFogBoundary's gl_SetFog: the wall's own light and its sector's fog.
	zx::levelmesh::CaptureLevelShading(dl.lightLevel, dl.relLight + getExtraLight(), cm, mp, false);
	mp.lightLevel = dl.lightLevel;
	mp.lightColor = cm.LightColor.d;
	mp.fadeColor = cm.FadeColor.d;
	mp.fogBoundary = true;
	mp.blendMode = 1;
	const float dx = x2 - x1, dy = y2 - y1;
	const float len = sqrtf(dx*dx + dy*dy);
	if (len > 0.0001f) { mp.normX = dy / len; mp.normY = 0.f; mp.normZ = -dx / len; }
	RegisterSegPiece(mp, seg);
	return true;
}

// [Doruk-Aksoy] Each wall last drawn from sector s that is not filed under it.
template <typename Fn>
static void ForWallsDrawnFrom(int s, Fn fn)
{
	g_polyWalls.ForEach(s, fn);
	g_windowWalls.ForEach(s, fn);
}

// [rc4l] Bake a seg from the map with no GLWall, each part and band in a fixed slot so a re-bake reuses the same mesh range.
// [Doruk-Aksoy] Where a lifted piece's texture hangs from: one of the wall's parts (0..kWallParts-1), a 3D floor's face, or nothing for a fog face's colour panel.
enum { kPieceUnused = -1, kPieceFace = kWallParts, kPieceFog };

// [Doruk-Aksoy] One baked piece's lift entry and how the bake placed it.
struct PieceLift
{
	int slot = -1;
	int source = kPieceUnused;
	int rover = -1;      // [Doruk-Aksoy] a face's 3D floor, by its index in the back sector's list
	bool inner = false;  // [Doruk-Aksoy] ...or in the front's, for an inward face
	float toV = 0.f;     // [Doruk-Aksoy] a face's row offsets, which its slab's texture height adds to
	WallPartLift lift;
};

// [Doruk-Aksoy] A wall a moved sector baked, whose later moves lift it in the shader while its planes keep their order: the planes it was baked on and, per piece slot, its lift entry and how the bake placed it.
struct WallLift
{
	bool valid = false;        // [Doruk-Aksoy] every piece it has can be lifted
	int boundPlanes = 0;       // [Doruk-Aksoy] the first of h that must hold still, since a piece measures its glow or colour gradient from them (ComputeBoundPlanes)
	bool moved = false;        // [Doruk-Aksoy] its entries hold a lift that a settle bake still owes
	int nh = 0;
	float h[kMaxLiftPlanes];
	LiftOrder order;
	unsigned long long shape = 0;
	unsigned lastLiftMs = 0;
	int renderType[kWallParts] = { 0, 0, 0 };
	float rowOffset[kWallParts] = { 0.f, 0.f, 0.f };
	float texHeight[kWallParts] = { 0.f, 0.f, 0.f };
	PieceLift piece[kMaxMapPieces];
};
static std::vector<WallLift> g_wallLifts;   // [Doruk-Aksoy] by SegCache::lift
static TArray<int> g_liftsMoved;            // [Doruk-Aksoy] segs whose entries hold a lift
static bool g_bakeForMove = false;          // [Doruk-Aksoy] set while a moved sector's walls bake, so they take lift entries

// [Doruk-Aksoy] A baked piece's glow and gradient (a tint strength of -2) among those that hold wl's planes still.
static void NoteBoundPlanes(WallLift &wl, const MeshPiece &mp)
{
	const int bound = ComputeBoundPlanes(mp.glowTop[3] > 0.f || mp.glowBottom[3] > 0.f, mp.tint.strength < -1.5f);
	if (bound > wl.boundPlanes) wl.boundPlanes = bound;
}

// [Doruk-Aksoy] Lift states whose wall is gone, for the next wall that needs one.
static std::vector<int> g_spareWallLifts;

static int TakeWallLift()
{
	if (g_spareWallLifts.empty())
	{
		g_wallLifts.emplace_back();
		return (int)g_wallLifts.size() - 1;
	}
	const int lift = g_spareWallLifts.back();
	g_spareWallLifts.pop_back();
	g_wallLifts[lift] = WallLift();
	return lift;
}

static void ForgetLifts()
{
	g_wallLifts.clear();
	g_spareWallLifts.clear();
	g_liftsMoved.Clear();
	ComputeClearLifts(LevelLifts());
}

// [Doruk-Aksoy] Whether seg's walls could lift at all: level planes on both sides, no height transfer or fog boundary, and no polyobject.
static bool SegMayLift(const seg_t *seg)
{
	// [Doruk-Aksoy] Nor a wall cut to its portal's far sector, whose moves bake it again.
	if (!fua_mesh_liftwalls || (seg->sidedef->rc.Flags & WALLF_POLYOBJ) || zx::surfaces::PortalFarSector(seg) != NULL) return false;
	const sector_t *const both[2] = { seg->frontsector, seg->backsector };
	for (int i = 0; i < 2; i++)
	{
		const sector_t *s = both[i];
		if (s == NULL) continue;
		if (zx::fakeflat::ViewDependent(s)) return false;
		if ((s->rc.floorplane.a | s->rc.floorplane.b | s->rc.ceilingplane.a | s->rc.ceilingplane.b) != 0) return false;
	}
	return !SegFogBoundary(seg);
}

// [Doruk-Aksoy] Every height a wall's pieces can stand on, in a fixed order (its sectors' four, the back's 3D floors, the front's, the front's light boundaries), with a mix of the slabs and lights they come from; -1 when one is sloped or there are too many.
static int WallLiftHeights(const seg_t *seg, float *h, unsigned long long &shape)
{
	zx::surfaces::WallPlaneHeights(seg, h);
	int n = 4;
	shape = 1469598103934665603ull;
	const sector_t *const sides[2] = { seg->backsector, seg->frontsector };
	for (int i = 0; i < 2; i++)
	{
		if (sides[i] == NULL || sides[i]->e == NULL) continue;
		const TArray<F3DFloor *> &ff = sides[i]->e->rcXFloor.ffloors;
		shape = ComputeLiftShapeMix(shape, ff.Size());
		for (unsigned k = 0; k < ff.Size(); k++)
		{
			const F3DFloor *rover = ff[k];
			shape = ComputeLiftShapeMix(ComputeLiftShapeMix(shape, (unsigned long long)(uintptr_t)rover), rover != NULL ? (unsigned long long)rover->flags : 0ull);
			if (rover == NULL || !(rover->flags & FF_EXISTS)) continue;
			if (n + 2 > kMaxLiftPlanes || (rover->top.plane->a | rover->top.plane->b | rover->bottom.plane->a | rover->bottom.plane->b) != 0) return -1;
			float z[2];
			PlaneAt(rover->top, 0.f, 0.f, 0.f, 0.f, z);
			h[n++] = z[0];
			PlaneAt(rover->bottom, 0.f, 0.f, 0.f, 0.f, z);
			h[n++] = z[0];
		}
	}
	const TArray<lightlist_t> *lights = NULL;
	const int nLights = BandLights(seg, lights);
	shape = ComputeLiftShapeMix(shape, (unsigned long long)nLights);
	for (int i = 1; i < nLights; i++)
	{
		const lightlist_t &ll = (*lights)[i];
		shape = ComputeLiftShapeMix(ComputeLiftShapeMix(shape, (unsigned long long)(uintptr_t)ll.p_lightlevel), (unsigned long long)(uintptr_t)ll.extra_colormap);
		if (n + 1 > kMaxLiftPlanes || (ll.plane.a | ll.plane.b) != 0) return -1;
		float z[2];
		zx::levelmesh::ComputeBandBottomAtEnds(ToBandPlane(ll.plane), 0.f, 0.f, 0.f, 0.f, z);
		h[n++] = z[0];
	}
	return n;
}

// [Doruk-Aksoy] Slot k's lift entry for a piece just baked level between two of the wall's planes, its texture hung from anchor with v vAnchor there; -1, and the wall no longer lifts, when it stands on none.
static int PieceLiftSlot(WallLift *wl, int k, int source, const float *top, const float *bottom, float anchor, float vAnchor, float texHeight, bool vShift)
{
	if (wl == NULL) return -1;
	PieceLift &pl = wl->piece[k];
	if (top[0] != top[1] || bottom[0] != bottom[1] ||
		!ComputeWallPartBake(wl->h, wl->nh > 0 ? wl->nh : 0, top[0], bottom[0], anchor, vAnchor, texHeight, vShift, pl.lift))
	{
		wl->valid = false;
		return -1;
	}
	if (pl.slot < 0) pl.slot = ComputeAllocLift(LevelLifts());
	if (pl.slot < 0) { wl->valid = false; return -1; }
	pl.source = source;
	return pl.slot;
}

int BakeSegFromMap(int segIndex)
{
	// [rc4l] DECLINED (-1) and "took it, made nothing" (0) differ: a declined seg is squashed by its caller, while one taken has already squashed every slot it did not fill, and squashing it again re-dirtied ranges just written, every frame.
	if (!g_enabled) return -1;
	if (segIndex < 0 || (unsigned)segIndex >= g_cache.Size()) return -1;
	if (segs == NULL || segIndex >= numsegs) return -1;
	const seg_t *seg = &segs[segIndex];
	if (seg->sidedef == NULL || seg->linedef == NULL || seg->frontsector == NULL) return -1;

	SegCache &sc = g_cache[segIndex];

	zx::surfaces::DerivedWallLight lights3[kSideParts];
	FColormap cmFrom;
	// One quad per sidedef -- see SegOwnsItsSide. Every other seg on it would build the same four
	// corners again, in the same plane, and the two would stipple against each other.
	if (!SegOwnsItsSide(segIndex)) return -1;
	// [rc4l] A seg whose light cannot be derived keeps its ranges as they are; squashing them here is what put a hole in dbab01.
	if (!zx::surfaces::BuildDerivedWallLights(seg, lights3, cmFrom)) return -1;
	sc.mapBaked = true;
	RecordSideBaked(int(seg->sidedef - sides));

	// [Doruk-Aksoy] A wall a moved sector bakes takes lift entries, set here to lift nothing, so its next moves rise in the shader.
	WallLift *wl = NULL;
	if (sc.lift < 0 && g_bakeForMove && SegMayLift(seg)) sc.lift = TakeWallLift();
	if (sc.lift >= 0)
	{
		wl = &g_wallLifts[sc.lift];
		wl->valid = SegMayLift(seg);
		wl->boundPlanes = 0;
		wl->moved = false;
		wl->nh = WallLiftHeights(seg, wl->h, wl->shape);
		if (wl->nh < 0 || !ComputeLiftOrderOf(wl->h, wl->nh, wl->order)) wl->valid = false;
		for (int k = 0; k < kMaxMapPieces; k++)
		{
			wl->piece[k].source = kPieceUnused;
			if (wl->piece[k].slot >= 0) ComputeSetLift(LevelLifts(), wl->piece[k].slot, ComputeFlatLift(0.f, 0.f));
		}
	}

	// [rc4l] A horizon line or a mirror is taken and left empty, since GL draws no wall on either -- see features/horizon and RenderMirrors.
	if (LineDrawsNoWall(seg))
	{
		for (int k = 0; k < kMaxMapPieces; k++) MeshSquash(sc.pieces[k].range);
		return 0;
	}

	// [rc4l] The light bands the sector's 3D floors cast on every wall in it.
	//
	// A sector with 3D floors has no single light level: each floor contributes a band, and a wall
	// crossing one is drawn as two pieces with two lights. Computed per part because the span being
	// cut is the part's -- see wallbands_compute for the rule, which is GLWall::SplitWall's.
	sc.hasOwnLitPiece = false;   // [rc4l] set below; a fog boundary or a flood is a piece a reshade cannot redo
	g_polyWalls.Note(segIndex, zx::surfaces::PolyWallHost(seg));
	g_windowWalls.Note(segIndex, zx::surfaces::PortalFarSector(seg));

	int made = 0;
	for (int part = 0; part < kWallParts; part++)
	{
		const int slot0 = part * kBandsPerPart;
		const int partType = ComputePartRenderType(part, seg->backsector != NULL);
		const int which = ComputeWallPartSide(part);
		const zx::surfaces::DerivedWallLight &dl = lights3[which];

		zx::surfaces::DerivedWallSpan d;
		if (!zx::surfaces::BuildDerivedWallSpan(seg, partType, d))
		{
			// [rc4l] Nothing here now -- SQUASH it, do not give the range back.
			//
			// A part that comes and goes is the normal case: a door's upper exists when it is shut
			// and not when it is open, several times a second. Retiring the range means the next
			// re-bake allocates a fresh one at a different offset, which is a rebatch, which is a
			// full scene rebuild -- 4869 of them on dbab04 before this line said squash. Squashing
			// keeps the range so the geometry can come back into it, which is exactly the reasoning
			// InvalidateMovedSectors gives for doing the same thing.
			for (int k = 0; k < kBandsPerPart; k++) MeshSquash(sc.pieces[slot0 + k].range);
			continue;
		}

		// [Doruk-Aksoy] A two-sided middle at alpha 0 draws nothing, so its slots are squashed like a part that is not there.
		if (partType == RENDERWALL_M2S && !LineMidBlend(seg->linedef, d.material).drawn)
		{
			for (int k = 0; k < kBandsPerPart; k++) MeshSquash(sc.pieces[slot0 + k].range);
			continue;
		}

		// [rc4l] A flooded gap is one piece lit like the plane it shows, as DrawFloodedPlane lights it, so it takes no bands.
		if (d.flood)
		{
			if (wl != NULL) wl->valid = false;
			if (BakeFloodPiece(sc.pieces[slot0].range, d)) { sc.hasOwnLitPiece = true; made++; }
			for (int k = 1; k < kBandsPerPart; k++) MeshSquash(sc.pieces[slot0 + k].range);
			continue;
		}

		PartBand bands[kBandsPerPart];
		const int n = DerivedPartBands(seg, d, dl, bands);
		if (n <= 0)
		{
			for (int k = 0; k < kBandsPerPart; k++) MeshSquash(sc.pieces[slot0 + k].range);
			continue;
		}

		// [rc4l] GL draws a blended middle, or one between a sector and itself, unsplit.
		const bool twoSidedMid = partType == RENDERWALL_M2S;
		const bool takesSeams = ComputeWallTakesSeams(twoSidedMid && LineMidBlend(seg->linedef, d.material).blendMode != 0,
			twoSidedMid && seg->frontsector == seg->backsector);
		// [Doruk-Aksoy] A level part's bands lift, each on the planes it stands between with the part's texture; a blended middle or a camera's bakes the wall again when it moves.
		WallLift *partLift = wl;
		if (wl != NULL && (twoSidedMid || d.canvas)) { wl->valid = false; partLift = NULL; }
		if (partLift != NULL)
		{
			wl->renderType[part] = partType;
			wl->rowOffset[part] = d.rowOffset;
			wl->texHeight[part] = d.texHeight;
		}
		const float spanTop0 = d.ztop[0], spanBottom0 = d.zbottom[0];
		const float spanTop1 = d.ztop[1], spanBottom1 = d.zbottom[1];
		const float h0 = spanTop0 - spanBottom0, h1 = spanTop1 - spanBottom1;
		for (int bi = 0; bi < n; bi++)
		{
			const zx::surfaces::WallBand &band = bands[bi].band;
			MeshRange &range = sc.pieces[slot0 + bi].range;

			// v follows z linearly across the whole wall, so a band takes its own v off the parent's
			// pair rather than recomputing it from the texture -- the same interpolation SplitWall
			// does when it cuts a copy of itself.
			const float vt0 = (h0 != 0.f) ? d.vTop[0] + (spanTop0 - band.ztop[0])    * (d.vBottom[0] - d.vTop[0]) / h0 : d.vTop[0];
			const float vb0 = (h0 != 0.f) ? d.vTop[0] + (spanTop0 - band.zbottom[0]) * (d.vBottom[0] - d.vTop[0]) / h0 : d.vBottom[0];
			const float vt1 = (h1 != 0.f) ? d.vTop[1] + (spanTop1 - band.ztop[1])    * (d.vBottom[1] - d.vTop[1]) / h1 : d.vTop[1];
			const float vb1 = (h1 != 0.f) ? d.vTop[1] + (spanTop1 - band.zbottom[1]) * (d.vBottom[1] - d.vTop[1]) / h1 : d.vBottom[1];

			const SeamVertex corners[4] = { { d.x1, d.y1, band.zbottom[0], d.uLeft, vb0 }, { d.x1, d.y1, band.ztop[0], d.uLeft, vt0 },
				{ d.x2, d.y2, band.ztop[1], d.uRight, vt1 }, { d.x2, d.y2, band.zbottom[1], d.uRight, vb1 } };
			bool seamUpper, seamLower;
			ComputeBandSeams(bi, n, seamUpper, seamLower);
			if (!StoreWallFan(range, corners, SeamSplitsOf(seg, d.fracLeft, d.fracRight, takesSeams, seamUpper, seamLower))) { MeshSquash(range); continue; }

			MeshPiece mp;
			mp.range = range;
			mp.material = d.material;

			// [rc4l] The band's light, by GLWall::Put3DWall's rule.
			//
			// Only the light LEVEL is conditional -- a band whose level points at the seg's own
			// sector is a light-transfer effect and must not override it -- while the colormap is
			// copied whenever the piece went through Put3DWall at all. The uppermost piece does not:
			// SplitWall puts that one with PutWall, which alters neither.
			const int lightLevel = bands[bi].lightLevel;
			FColormap cm;
			cm = cmFrom;
			// Remembered so ReshadeSegFromMap can redo exactly this without re-deriving the wall.
			sc.bandLight[slot0 + bi] = (signed char)bands[bi].lightEntry;
			if (bands[bi].lightEntry >= 0) cm.CopyLightColor(bands[bi].lightFrom);

			zx::levelmesh::CaptureLevelShadingFrom(lightLevel, dl.relLight + getExtraLight(), cm, mp, false,
				bands[bi].lightEntry >= 0 ? zx::levelmesh::SectorLightRef() : WallLightGuess(seg, which, d.material));
			BakeWallGlow(mp, zx::surfaces::WallFront(seg), lightLevel, cm.LightColor.d);
			BakeWallColors(mp, seg, which);
			mp.liftSlot = PieceLiftSlot(partLift, slot0 + bi, part, band.ztop, band.zbottom, d.ztop[0], d.vTop[0], d.texHeight, d.vShifted);
			if (wl != NULL) NoteBoundPlanes(*wl, mp);
			// [rc4l] AFTER CaptureShading, which ends by clearing baseTex.
			//
			// It sets the fields a surface has no opinion about -- blend mode, alpha, sort position,
			// base texture -- back to their defaults, on the assumption the caller fills in whatever
			// it actually knows afterwards. The capture path does exactly that and has always been
			// fine. This one set it BEFORE and had it wiped every time: 1800 of dbab02's map-baked
			// walls carried no base texture at all, which is the identity the animation pass
			// re-resolves a material from, so a map-driven nukage wall could never have flowed.
			mp.baseTex = d.baseTex;
			mp.lightLevel = lightLevel;
			mp.lightColor = cm.LightColor.d;
			mp.fadeColor = cm.FadeColor.d;
			// [rc4l] A two-sided middle blends as GL draws it: the linedef's alpha and style, or the texture's own see-through texels.
			if (partType == RENDERWALL_M2S)
			{
				const MidTextureBlend mb = LineMidBlend(seg->linedef, d.material);
				mp.alpha = mb.alpha;
				mp.blendMode = mb.blendMode;
			}
			// [rc4l] The wall's normal: perpendicular to its direction, in mesh space (x, z-up, y), on
			// the side the winding faces -- the same rule the capture path uses, so front faces agree.
			{
				const float dx = d.x2 - d.x1, dy = d.y2 - d.y1;
				const float len = sqrtf(dx*dx + dy*dy);
				if (len > 0.0001f) { mp.normX = dy / len; mp.normY = 0.f; mp.normZ = -dx / len; }
			}
			mp.plain = ComputeWallPlainPass(partType);
			RegisterSegPiece(mp, seg);
			made++;
		}
		// Bands this part no longer has: hold the range, do not give it back.
		for (int k = n; k < kBandsPerPart; k++) MeshSquash(sc.pieces[slot0 + k].range);
	}
	// [rc4l] ...and the wall faces the sector's 3D floors put on this sidedef.
	//
	// A 3D floor is a slab hanging in the sector on the OTHER side of this line, and each one cuts a
	// block out of the wall behind it. GL builds these during its walk (DoFFloorBlocks), so when the
	// walk stops they vanish -- on dbab02 that was every red rock panel and the whole of that map's
	// 4.0% against the GL-driven picture.
	//
	// The slabs come from the BACK sector, because a slab is drawn on the wall you see it against.
	// The walk itself -- clip each to what the last one left, stop at the wall's bottom -- is in
	// ffblocks_compute, where it is tested against the cases GL's loop encodes.
	// [Doruk-Aksoy] The front sector's own slabs add the faces an eye inside them sees, as water's sides.
	// [rc4l] The faces themselves come from DerivedFFFaces, which the decals hang on too.
	{
		// [Doruk-Aksoy] Lit by the upper's light, as UZDoom lights DoFFloorBlocks.
		const zx::surfaces::DerivedWallLight &dl = lights3[kSideTop];
		FFFace faces[kMaxFFBlocks];
		const int nb = DerivedFFFaces(seg, dl, faces, kMaxFFBlocks);
		for (int bi = 0; bi < nb; bi++)
		{
			const FFFace &f = faces[bi];
			F3DFloor *rover = f.rover;
			MeshRange &range = sc.pieces[kFFSlot0 + bi].range;

			// [rc4l] Which texture, by BuildFFBlock's rule: the sidedef's upper or lower when the
			// slab asks for one, and otherwise the MASTER sidedef's middle -- the line that
			// defines the 3D floor, not the one being drawn on.
			const bool isFog = (rover->flags & FF_FOG) != 0;
			if (isFog)
			{
				// The fog plane defines the light, not the front sector -- GL's own comment.
				lightlist_t *fl = (rover->target != NULL && rover->top.plane != NULL) ?
					zx::gamecopy::GetPlaneLight(rover->target, *rover->top.plane, true) : NULL;
				if (fl == NULL || fl->extra_colormap == NULL) { MeshSquash(range); continue; }

				// [rc4l] A colour layer RenderTranslucentWall draws unsplit.
				const SeamVertex fogCorners[4] = { { f.x1, f.y1, f.bottom[0], 0.f, 0.f }, { f.x1, f.y1, f.top[0], 0.f, 0.f },
					{ f.x2, f.y2, f.top[1], 0.f, 0.f }, { f.x2, f.y2, f.bottom[1], 0.f, 0.f } };
				if (!StoreWallFan(range, fogCorners, NoSeams())) { MeshSquash(range); continue; }

				MeshPiece fmp;
				fmp.range = range;
				fmp.material = NULL;   // no texture: the panel is its colour and nothing else
				fmp.fogLayer = true;
				FColormap fcm;
				fcm.Clear();
				fcm.LightColor = fl->extra_colormap->Fade;
				zx::levelmesh::CaptureLevelShading(gl_ClampLight(*fl->p_lightlevel), 0, fcm, fmp, false);
				fmp.baseTex = NULL;
				fmp.lightLevel = gl_ClampLight(*fl->p_lightlevel);
				fmp.lightColor = fcm.LightColor.d;
				fmp.fadeColor = fcm.FadeColor.d;
				fmp.alpha = rover->alpha / 255.0f;
				fmp.blendMode = ComputeSurfaceBlendMode((rover->flags & FF_ADDITIVETRANS) != 0,
					fmp.alpha);
				{
					const float dx = f.x2 - f.x1, dy = f.y2 - f.y1;
					const float len = sqrtf(dx*dx + dy*dy);
					if (len > 0.0001f) { fmp.normX = dy / len; fmp.normY = 0.f; fmp.normZ = -dx / len; }
				}
				// [Doruk-Aksoy] An untextured panel, so its v is unused.
				fmp.liftSlot = PieceLiftSlot(wl, kFFSlot0 + bi, kPieceFog, f.top, f.bottom, f.top[0], 0.f, 1.f, false);
				RegisterSegPiece(fmp, seg);
				// A fog boundary takes its light straight off the F3DFloor rather than from the
				// band list, so it is the one piece bandLight cannot describe -- see Reshade.
				sc.hasOwnLitPiece = true;
				made++;
				continue;
			}

			side_t *mastersd = FFControlSide(rover);
			FTextureID texid;
			int texpos;
			if (!FFFaceTexture(seg, rover, texid, texpos)) continue;

			const void *fmat = zx::materials::MaterialForTextureId(texid);
			if (fmat == NULL) { MeshSquash(range); continue; }

			FTexCoordInfo tci;
			const side_t *scalesd = (rover->flags & (FF_UPPERTEXTURE | FF_LOWERTEXTURE)) ?
				seg->sidedef : mastersd;
			zx::materials::MaterialTexCoordInfo(fmat, &tci, scalesd->rc.GetTextureXScale((side_t::ETexpart)texpos),
				scalesd->rc.GetTextureYScale((side_t::ETexpart)texpos));
			if (tci.mRenderHeight == 0) { MeshSquash(range); continue; }

			// u: the master's x offset plus this sidedef's, over the line's texel length -- the
			// same pair BuildFFBlock adds together.
			const float toU = (rover->flags & (FF_UPPERTEXTURE | FF_LOWERTEXTURE)) ? 0.f :
				FIXED2FLOAT(tci.TextureOffset(mastersd->rc.GetTextureXOffset(side_t::mid)));
			const float ul = tci.FloatToTexU(toU +
				FIXED2FLOAT(tci.TextureOffset(seg->sidedef->rc.GetTextureXOffset(side_t::mid))));
			const float uR = ul + tci.FloatToTexU(seg->sidedef->TexelLength);

			// v: measured DOWN from the slab's own texture height, which is the plane's, not the
			// wall's -- a 3D floor's texture hangs off the slab and not off the sector.
			float toV = (rover->flags & (FF_UPPERTEXTURE | FF_LOWERTEXTURE)) ? 0.f :
				FIXED2FLOAT(tci.RowOffset(mastersd->rc.GetTextureYOffset(side_t::mid)));
			toV += FIXED2FLOAT(tci.RowOffset(seg->sidedef->rc.GetTextureYOffset(side_t::mid)));
			const float texh = FIXED2FLOAT(*rover->top.texheight);
			const float vt0 = tci.FloatToTexV(toV + texh - f.top[0]);
			const float vt1 = tci.FloatToTexV(toV + texh - f.top[1]);
			const float vb0 = tci.FloatToTexV(toV + texh - f.bottom[0]);
			const float vb1 = tci.FloatToTexV(toV + texh - f.bottom[1]);

			// [rc4l] A blended slab's face is drawn unsplit, an opaque one split all round.
			const SeamVertex faceCorners[4] = { { f.x1, f.y1, f.bottom[0], ul, vb0 }, { f.x1, f.y1, f.top[0], ul, vt0 },
				{ f.x2, f.y2, f.top[1], uR, vt1 }, { f.x2, f.y2, f.bottom[1], uR, vb1 } };
			const bool faceSeams = ComputeWallTakesSeams((rover->flags & (FF_TRANSLUCENT | FF_ADDITIVETRANS)) != 0, false);
			if (!StoreWallFan(range, faceCorners, SeamSplitsOf(seg, 0.f, 1.f, faceSeams, true, true))) { MeshSquash(range); continue; }

			MeshPiece mp;
			mp.range = range;
			mp.material = fmat;
			int ffLight = f.light;
			FColormap cm;
			cm = cmFrom;
			if (f.lightFrom != NULL) cm.CopyLightColor(f.lightFrom);
			sc.bandLight[kFFSlot0 + bi] = (signed char)f.lightIndex;
			zx::levelmesh::CaptureLevelShading(ffLight, dl.relLight + getExtraLight(), cm, mp, false);
			BakeWallGlow(mp, seg->frontsector, ffLight, cm.LightColor.d);
			BakeWallColors(mp, seg, kSideMid);
			mp.baseTex = TexMan.ByIndex(texid.GetIndex());
			mp.lightLevel = ffLight;
			mp.lightColor = cm.LightColor.d;
			mp.fadeColor = cm.FadeColor.d;
			// A translucent or additive slab is not opaque, the way a 3D floor's own plane is not.
			if (rover->flags & (FF_TRANSLUCENT | FF_ADDITIVETRANS))
			{
				mp.alpha = rover->alpha / 255.0f;
				mp.blendMode = ComputeSurfaceBlendMode((rover->flags & FF_ADDITIVETRANS) != 0,
					mp.alpha);
			}
			{
				const float dx = f.x2 - f.x1, dy = f.y2 - f.y1;
				const float len = sqrtf(dx*dx + dy*dy);
				if (len > 0.0001f) { mp.normX = dy / len; mp.normY = 0.f; mp.normZ = -dx / len; }
			}
			// [Doruk-Aksoy] A face hangs from its slab's texture height, which rises with the slab.
			mp.liftSlot = PieceLiftSlot(wl, kFFSlot0 + bi, kPieceFace, f.top, f.bottom, f.top[0], vt0, (float)tci.mRenderHeight, false);
			if (mp.liftSlot >= 0)
			{
				PieceLift &pl = wl->piece[kFFSlot0 + bi];
				pl.toV = toV;
				pl.rover = -1;
				pl.inner = f.inner;
				const TArray<F3DFloor *> &ff = (f.inner ? seg->frontsector : seg->backsector)->e->rcXFloor.ffloors;
				for (unsigned k = 0; k < ff.Size(); k++) if (ff[k] == rover) pl.rover = (int)k;
				if (pl.rover < 0) wl->valid = false;
				NoteBoundPlanes(*wl, mp);
			}
			RegisterSegPiece(mp, seg);
			made++;
		}
		for (int k = nb; k < kMaxFFBlocks; k++) MeshSquash(sc.pieces[kFFSlot0 + k].range);
	}

	// [rc4l] ...and a fog boundary sheet where a fogged sector meets a clear one.
	// [Doruk-Aksoy] Lit by the middle's light, as UZDoom's DoMidTexture draws the fog boundary.
	if (BakeFogSheet(seg, sc.pieces[kFogSheetSlot].range, lights3[kSideMid], cmFrom)) { sc.hasOwnLitPiece = true; made++; if (wl != NULL) wl->valid = false; }
	else MeshSquash(sc.pieces[kFogSheetSlot].range);

	sc.bakedCount = kMaxMapPieces;
	return made;
}

// [rc4l] Every wall in the level, from the map, in one pass; how many parts it built.
int BakeLevelFromMap()
{
	if (segs == NULL || numsegs <= 0) return 0;
	g_bakedSeamless = r_seamless;
	g_bakedShading = RenderShadingEnv(false);
	int made = 0;
	for (int i = 0; i < numsegs; i++) { const int m = BakeSegFromMap(i); if (m > 0) made += m; }
	KeepBakedLooks();
	return made;
}

// [rc4l] How many vertices the mesh actually holds for one part of one seg.
//
// Every other question about the map bake has been asked of the derivation, which can answer "yes I
// would build that" for a part the bake then does not build -- because the bake also needs a light,
// and needs MeshStore to accept it. This asks the MESH, which is the only thing the frame is drawn
// from. Part is 0 upper, 1 lower, 2 middle, matching BakeSegFromMap's slots.
int MapBakePartCount(int segIndex, int part)
{
	if ((unsigned)segIndex >= g_cache.Size()) return -1;
	if (part < 0 || part >= 3) return -1;
	// [rc4l] A part is spread across its BANDS, so the answer is their sum and not one slot.
	//
	// Reading slot `part` alone was right until a wall could be cut into bands and the lower moved
	// from slot 1 to slot 5. The probe then reported 718 parts missing from a mesh that had all of
	// them, which is a diagnostic lying in the direction that costs the most time.
	int total = 0;
	for (int k = 0; k < kBandsPerPart; k++)
		total += (int)g_cache[segIndex].pieces[part * kBandsPerPart + k].range.count;
	return total;
}


void InvalidateAll()
{
	// [rc4l] Flats share the same mesh, so they invalidate together or a backend sees a half-stale world.
	zx::levelmesh::ClearFlats();
	zx::levelmesh::ClearSprites();
}


void GetCoverage(CoverageStats &out)
{
	out.segs = (int)g_cache.Size();
	out.baked = out.pieces = 0;
	// [rc4l] Minisegs -- BSP-generated segs with no sidedef -- draw nothing at all, so counting them
	// against coverage understates it badly. Sunder MAP10 has 54845 segs but only 26691 sides, and
	// without this split "28% of segs baked" reads as a bug rather than as arithmetic.
	out.drawableSegs = 0;
	for (int i = 0; i < numsegs; i++)
		if (segs[i].sidedef != NULL) out.drawableSegs++;
	for (unsigned i = 0; i < g_cache.Size(); i++)
	{
		int p = 0;
		for (int k = 0; k < g_cache[i].pieceCount; k++)
			if (g_cache[i].pieces[k].range.count > 0) p++;
		if (p > 0) out.baked++;
		out.pieces += p;
	}
}

// [rc4l] How many sectors moved on the last frame InvalidateMovedSectors ran, for its stats.
static int g_movedThisFrame = 0;

// [rc4l] Why a sector was dirty, not just that it was.
//
// InvalidateMovedSectors treats every dirty sector as one that MOVED and answers with a full
// geometry re-derive. But sector_t bumps fua_dirty for light changes too, and Doom's light effects
// -- flicker, strobe, glow -- run every tic. So a room with a flickering lamp can be re-deriving its
// walls from the map several times a second to express a light level. Counted here so the guess
// stops being a guess.
int g_dirtyLightOnly = 0, g_dirtyGeometry = 0;
// [rc4l] One timer for the WHOLE loop, not one per piece.
//
// An earlier profile put a timer around each piece and spent twelve thousand clock reads a frame
// measuring a frame it had made slower. The question here is only "how much of the frame is this
// loop", so one read either side answers it and costs nothing.
static double g_invalMs = 0.0; static int g_invalFrames = 0; static int g_segsBaked = 0;
static int g_segsReshaded = 0;
// The last frame's own figures, not the running totals -- so a frame-time breakdown can ask what
// THIS frame spent rather than what the level has spent since it loaded.
static double g_invalMsLast = 0.0; static int g_sectorsLast = 0;   // segs that took the light-only path instead of a full re-derive
static TArray<SectorLook> g_lastLook;
static TArray<SectorLook> g_lastControl;   // [MGOOOOOO] and of the sector a height transfer draws it from
static TArray<int> g_sectorFaces;          // [MGOOOOOO] FaceChanges as of the last sweep
static int g_dirtyNoChange = 0;   // dirty, but nothing that shows on a wall actually differed

double InvalidationMsLastFrame() { return g_invalMsLast; }
int    SectorsDirtyLastFrame()   { return g_sectorsLast; }

void SectorDirtyBreakdown(int &lightOnly, int &geometry)
{
	lightOnly = g_dirtyLightOnly;
	geometry  = g_dirtyGeometry;
}

// [rc4l] Re-run the whole-map wall bake now, to tell a bake that was wrong from one that went stale.
DIAG_ONLY_CCMD( fua_mapbake_now )
{
	Printf( "%d wall parts rebuilt from the map\n", zx::levelmesh::BakeLevelFromMap( ) );
}

DIAG_ONLY_CCMD( fua_bake_dirty )
{
	Printf( "sector invalidations since load: %d light-only, %d moved a plane, %d re-baked in the last frame\n",
		g_dirtyLightOnly, g_dirtyGeometry, g_movedThisFrame );
	Printf( "  %d were dirty with nothing visibly changed\n", g_dirtyNoChange );
	Printf( "  scrolled in place: %d sides, %d flats\n", g_sidesRescrolled, zx::levelmesh::GetFlatRescrolls( ) );
	Printf( "  reshade declined: %d 3D-floor, %d no light, %d not the side owner, %d piece missing\n",
		g_reshadeFF, g_reshadeNoLight, g_reshadeNotOwner, g_reshadeNoPiece );
	{
		unsigned int used = 0, parked = 0; int reuses = 0, reallocs = 0;
		zx::levelmesh::MeshArenaStats( used, parked, reuses, reallocs );
		Printf( "  arena: %u verts held, %u parked on the free list, %d reused, %d size changes\n",
			used, parked, reuses, reallocs );
		unsigned int pieces = 0, indexed = 0;
		zx::levelmesh::MeshPieceListStats( pieces, indexed );
		Printf( "  pieces: %u records, %u offsets indexed\n", pieces, indexed );
	}
	if ( g_invalFrames > 0 )
		Printf( "  invalidation loop: %.3f ms/frame over %d frames, %.1f baked + %.1f reshaded per frame\n",
			g_invalMs / g_invalFrames, g_invalFrames,
			(double)g_segsBaked / g_invalFrames, (double)g_segsReshaded / g_invalFrames );
	if ( argv.argc() > 1 )
	{
		g_dirtyLightOnly = 0; g_dirtyGeometry = 0; g_dirtyNoChange = 0;
		g_reshadeFF = 0; g_reshadeNoLight = 0; g_reshadeNotOwner = 0; g_reshadeNoPiece = 0;
		g_invalMs = 0.0; g_invalFrames = 0; g_segsBaked = 0; g_segsReshaded = 0;
		g_sidesRescrolled = 0;
		Printf( "  (counters reset)\n" );
	}
}

// [Doruk-Aksoy] The invalidation pass under way (0 outside one), and each seg's and sector's last bake in a pass, so a wall two moved sectors share or a sector two moved 3D floors sit in bakes once.
static unsigned g_bakePass = 0, g_bakePassSerial = 0;
static TArray<PassBake> g_segPass, g_flatPass;

// [Doruk-Aksoy] Whether entry i of marks bakes in the pass under way, which every ask outside a pass does.
static bool BakeDueInPass(TArray<PassBake> &marks, unsigned i, unsigned count, bool derive)
{
	if (g_bakePass == 0) return true;
	if (marks.Size() < count) marks.Resize(count);
	if (ComputeBakeInPass(marks[i], g_bakePass, derive)) return true;
	ZX_COUNT("mesh/bakes_spared", "bakes", 1);
	return false;
}

// [Doruk-Aksoy] A moved sector's wall lifted in the shader instead of baked again; false when it must bake, its planes having changed order or it being one a lift cannot place.
static bool LiftSeg(int idx)
{
	SegCache &sc = g_cache[idx];
	if (sc.lift < 0 || segs == NULL || idx >= numsegs) return false;
	WallLift &wl = g_wallLifts[sc.lift];
	const seg_t *seg = &segs[idx];
	if (!wl.valid || !SegMayLift(seg)) return false;
	float h[kMaxLiftPlanes];
	unsigned long long shape = 0;
	const int n = WallLiftHeights(seg, h, shape);
	if (n < 0 || shape != wl.shape || !ComputeLiftOrderHolds(wl.order, h, n)) return false;
	if (!ComputeBoundPlanesHeld(wl.h, h, wl.boundPlanes)) return false;
	// [Doruk-Aksoy] Each part's texture top, read once for all its bands.
	float texTop[kWallParts];
	bool texRead[kWallParts] = { false, false, false };
	LiftEntry e[kMaxMapPieces];
	for (int k = 0; k < kMaxMapPieces; k++)
	{
		const PieceLift &pl = wl.piece[k];
		if (pl.source == kPieceUnused) continue;
		float top = 0.f;
		if (pl.source == kPieceFace)
			top = pl.toV + FIXED2FLOAT(*(pl.inner ? seg->frontsector : seg->backsector)->e->rcXFloor.ffloors[pl.rover]->top.texheight);
		else if (pl.source < kWallParts)
		{
			const int p = pl.source;
			if (!texRead[p] && !zx::surfaces::WallTextureTopNow(seg, wl.renderType[p], wl.texHeight[p], wl.rowOffset[p], texTop[p])) return false;
			texRead[p] = true;
			top = texTop[p];
		}
		e[k] = ComputeWallPartLift(pl.lift, h, top);
	}
	for (int k = 0; k < kMaxMapPieces; k++) if (wl.piece[k].source != kPieceUnused) ComputeSetLift(LevelLifts(), wl.piece[k].slot, e[k]);
	if (!wl.moved) { wl.moved = true; g_liftsMoved.Push(idx); }
	wl.lastLiftMs = I_MSTime();
	ZX_COUNT("mesh/walls_lifted", "walls", 1);
	return true;
}

// [rc4l] Re-bake one seg whose sector or sidedef changed: re-light it when only the light moved, re-derive it otherwise.
// [Doruk-Aksoy] A move alone lifts it, once a pass however many moved sectors it borders, and a relight or a re-derive asked later in the pass still runs.
static void RebakeChangedSeg(int idx, bool geometryChanged, bool moved = false)
{
	if ((unsigned)idx >= g_cache.Size()) return;
	if (moved)
	{
		if (g_segPass.Size() < g_cache.Size()) g_segPass.Resize(g_cache.Size());
		PassBake &last = g_segPass[idx];
		if (ComputeLiftedInPass(last, g_bakePass)) { ZX_COUNT("mesh/lifts_spared", "walls", 1); return; }
		if (!ComputeDerivedInPass(last, g_bakePass) && LiftSeg(idx)) { last.liftedPass = g_bakePass; return; }
	}
	if (!BakeDueInPass(g_segPass, (unsigned)idx, g_cache.Size(), geometryChanged)) return;
	SegCache &sc = g_cache[idx];
	// [rc4l] Bake first and squash only what the bake declined, since squashing zeroes the range and defeats MeshStore's compare-before-upload (3.7x slower on wdiex02's flickering lights).
	int made = geometryChanged ? -2 : ReshadeSegFromMap(idx);
	if (made == -1 || made == -2)
	{
		g_bakeForMove = moved;
		made = BakeSegFromMap(idx);
		g_bakeForMove = false;
		g_segsBaked++;
		if (geometryChanged) ZX_COUNT("mesh/walls_rebuilt", "walls", 1);
	}
	else g_segsReshaded++;
	if (made < 0)   // [rc4l] declined: nothing of this seg is drawn now
	{
		// [rc4l] Squash, not release, so a later bake writes back over a range that stays allocated instead of the arena growing every frame the sector moves.
		for (int i = 0; i < kMaxMapPieces; i++)
			MeshSquash(sc.pieces[i].range);
	}
}

// [Doruk-Aksoy] Walls that stopped moving baked once more, which puts back exactly the seam splits a lift only moved in proportion.
static void SettleLiftedWalls()
{
	if (g_liftsMoved.Size() == 0 || !fua_mesh_settle) return;
	const unsigned now = I_MSTime();
	for (unsigned i = 0; i < g_liftsMoved.Size();)
	{
		const int idx = g_liftsMoved[i];
		WallLift *wl = ((unsigned)idx < g_cache.Size() && g_cache[idx].lift >= 0) ? &g_wallLifts[g_cache[idx].lift] : NULL;
		if (wl != NULL && wl->moved && !ComputeLiftSettles(wl->lastLiftMs, now)) { i++; continue; }
		if (wl != NULL && wl->moved) RebakeChangedSeg(idx, true);
		g_liftsMoved.Delete(i);
	}
}

void RebakeTransferSegs()
{
	if (!g_enabled) return;
	for (int s = 0; s < numsectors && (unsigned)s < g_sectorSegs.Size(); s++)
	{
		if (!zx::fakeflat::ViewDependent(&sectors[s])) continue;
		for (unsigned k = 0; k < g_sectorSegs[s].Size(); k++) RebakeChangedSeg(g_sectorSegs[s][k], true);
		ForWallsDrawnFrom(s, [](int seg) { RebakeChangedSeg(seg, true); });
	}
}

// [rc4l] A sector, then every sector it is a 3D floor in (XFloor.attached), whose planes, sides and light bands are drawn from it.
template <typename Fn>
static void ForSectorAndTargets(int s, Fn fn)
{
	fn(s);
	if (sectors[s].e == NULL) return;
	const TArray<sector_t *> &targets = sectors[s].e->XFloor.attached;
	for (unsigned k = 0; k < targets.Size(); k++) fn(int(targets[k] - sectors));
}

// [rc4l] A sector's own planes, which have no walk to notice them change, and the fake planes other subsectors copy from it.
static void RebakeSectorFlats(int sector)
{
	if (sector < 0 || !BakeDueInPass(g_flatPass, (unsigned)sector, (unsigned)numsectors, true)) return;
	zx::levelmesh::BakeFlatsForSector(sector);
	zx::levelmesh::RebakeFakesModelledOn(sector);
}

static SectorLook LookOf(const sector_t &s)
{
	SectorLook l;
	l.light = s.rc.lightlevel;
	l.floorD = s.rc.floorplane.d.Raw();
	l.ceilD = s.rc.ceilingplane.d.Raw();
	l.floorPic = s.rc.GetTexture(sector_t::floor).GetIndex();
	l.ceilPic = s.rc.GetTexture(sector_t::ceiling).GetIndex();
	l.colormap = s.rc.ColorMap;
	l.fogDensity = s.rc.FogDensity;
	for (int p = sector_t::floor; p <= sector_t::ceiling; p++)
	{
		PlaneLook &to = l.eachPlane[p];
		to.light = s.rc.planes[p].Light;
		to.flags = s.rc.planes[p].Flags;
		to.alpha = s.rc.planes[p].alpha.Raw();
		to.reflection = s.rc.reflect[p];
		to.glowColor = s.rc.planes[p].GlowColor;
		to.glowHeight = s.rc.planes[p].GlowHeight;
	}
	return l;
}

// [MGOOOOOO] The sector a height transfer in force draws s's planes and light from, or NULL.
static const sector_t *TransferControl(const sector_t &s) { return zx::fakeflat::ViewDependent(&s) ? s.heightsec : NULL; }

static SectorLook ControlLookOf(const sector_t &s)
{
	const sector_t *control = TransferControl(s);
	return control != NULL ? LookOf(*control) : SectorLook();
}

// [MGOOOOOO] A sector's changes and those of the sector it is drawn from as one count, which only grows, so a sector out of view owes its bake until a walk reaches it.
static int ShapeChanges(const sector_t &s)
{
	const sector_t *control = TransferControl(s);
	return s.rcShape + (control != NULL ? control->rcShape : 0);
}

static int PlacementChanges(const sector_t &s)
{
	const sector_t *control = TransferControl(s);
	return s.rcPlacement + (control != NULL ? control->rcPlacement : 0);
}

// [MGOOOOOO] The changes of the control lines that texture the sides of a sector's 3D floors as one count, since no walk reaches those lines.
static int FaceChanges(const sector_t &s)
{
	int n = 0;
	if (s.e == NULL) return n;
	const TArray<F3DFloor *> &ff = s.e->rcXFloor.ffloors;
	for (unsigned k = 0; k < ff.Size(); k++)
		if (const side_t *side = FFControlSide(ff[k])) n += side->rcShape;
	return n;
}

// [Doruk-Aksoy] The looks the map bake just drew every sector from, the copy's own, which a later change is measured against.
static void KeepBakedLooks()
{
	SizeWithRoom(g_lastLook, numsectors, leveledit::kSpareSectors);
	SizeWithRoom(g_lastControl, numsectors, leveledit::kSpareSectors);
	SizeWithRoom(g_sectorFaces, numsectors, leveledit::kSpareSectors);
	for (int i = 0; i < numsectors; i++)
	{
		g_lastLook[i] = LookOf(sectors[i]);
		g_lastControl[i] = ControlLookOf(sectors[i]);
		g_sectorFaces[i] = FaceChanges(sectors[i]);
	}
}

static void ForgetBakedLooks()
{
	g_lastLook.Clear();
	g_lastControl.Clear();
	g_sectorFaces.Clear();
}

// [rc4l] A sector's change since the last look, re-baking its walls and flats and those of any sector it is a 3D floor in.
static void InvalidateSector(int s, TArray<int> &fillMoved)
{
	if (s < 0 || s >= numsectors || (unsigned)s >= g_sectorDirty.Size()) return;
	if (!ComputeTakeChange(g_sectorDirty[s], ShapeChanges(sectors[s]))) return;
	g_movedThisFrame++;
	// [rc4l] fua_dirty says only that a setter ran (SetLightLevel, ChangeLightLevel, SetTexture, SetPlaneTexZ, ChangePlaneTexZ, SetColor, SetFade), and a strobe re-asserts its held level every tic, so a sector whose look did not change is skipped.
	const SectorLook now = LookOf(sectors[s]), control = ControlLookOf(sectors[s]);
	const int change = ::MAX(ComputeSectorRebake(g_lastLook[s], now), ComputeSectorRebake(g_lastControl[s], control));
	const bool onlyMoved = ComputeSectorOnlyMoved(g_lastLook[s], now);
	g_lastLook[s] = now;
	g_lastControl[s] = control;
	if (change == kSectorSame) { g_dirtyNoChange++; return; }
	if (change == kSectorMoved) g_dirtyGeometry++; else g_dirtyLightOnly++;
	// A texture change alters UVs, so only a pure relight may take the reshade path.
	const bool sectorMoved = change >= kSectorRetextured;
	if (sectorMoved) fillMoved.Push(s);

	// [rc4l] A 3D floor's control sector moves or relights the floors, sides and light bands of the sectors it sits in, so those go again with it.
	ForSectorAndTargets(s, [sectorMoved, onlyMoved](int t) {
		const TArray<int> &segList = g_sectorSegs[t];
		// [rc4l] Planes that held still cannot have moved the walls, so those segs only re-light (ReshadeSegFromMap) and anything else takes the full bake.
		{ ZX_ZONE("mesh/sector_segs"); for (unsigned k = 0; k < segList.Size(); k++) RebakeChangedSeg(segList[k], sectorMoved, onlyMoved); }
		ForWallsDrawnFrom(t, [sectorMoved](int seg) { RebakeChangedSeg(seg, sectorMoved); });
		{ ZX_ZONE("mesh/sector_flats"); RebakeSectorFlats(t); }
	});
}

// [rc4l] A sidedef a setter touched: a switch's texture, a scroller's offset, which no sector change reports.
static void InvalidateSide(int i, TArray<int> &fillSides)
{
	if (i < 0 || i >= numsides || (unsigned)i >= g_sideDirty.Size()) return;
	if (!ComputeTakeChange(g_sideDirty[i], sides[i].rcShape)) return;
	if (zx::levelmesh::SideTexturesChanged(i)) fillSides.Push(i);
	if (RescrollSide(i)) { g_sidesRescrolled++; return; }
	for (int k = 0; k < sides[i].numsegs; k++) RebakeChangedSeg(int(sides[i].segs[k] - segs), true);
}

// [MGOOOOOO] A sector whose 3D floors' control lines changed: the walls their sides are drawn on, those facing the sector.
static void InvalidateFaces(int s)
{
	if (s < 0 || s >= numsectors || (unsigned)s >= g_sectorFaces.Size()) return;
	if (!ComputeTakeChange(g_sectorFaces[s], FaceChanges(sectors[s]))) return;
	const TArray<int> &segList = g_sectorSegs[s];
	for (unsigned k = 0; k < segList.Size(); k++)
		if (segs[segList[k]].backsector == &sectors[s]) RebakeChangedSeg(segList[k], true);
}

// [rc4l] A sector whose floor or ceiling texture a scroller, its interpolation or a script placed: its flats and those of any sector it is a 3D floor in, since no wall is drawn from it.
static void ReplaceSectorFlats(int s)
{
	if (s < 0 || s >= numsectors || (unsigned)s >= g_sectorPlacement.Size()) return;
	if (ComputeTakeChange(g_sectorPlacement[s], PlacementChanges(sectors[s]))) ForSectorAndTargets(s, RebakeSectorFlats);
}

// [Doruk-Aksoy] What changes of the level's geometry owe the mesh until its next sweep: the sides to bake, and whether any flats too.
static std::vector<int> g_owedSides, g_owedSectors;
static bool g_owed = false;
static std::vector<int> g_changedNodes;
static bool g_nodesUnknown = true;

bool TakeChangedNodes(std::vector<int> &out)
{
	out.clear();
	out.swap(g_changedNodes);
	const bool known = !g_nodesUnknown;
	g_nodesUnknown = false;
	return known;
}

static void ForgetOwed()
{
	g_owedSides.clear();
	g_owedSectors.clear();
	g_sideStood.clear();
	g_owed = false;
	g_changedNodes.clear();
	g_nodesUnknown = true;
}

// [Doruk-Aksoy] A seg that draws nothing any more: its ranges and its lift go back.
static void DropSeg(SegCache &sc)
{
	for (int k = 0; k < kMaxMapPieces; k++) MeshRetireRange(sc.pieces[k].range);
	if (sc.lift >= 0)
	{
		for (int k = 0; k < kMaxMapPieces; k++) ComputeFreeLift(LevelLifts(), g_wallLifts[sc.lift].piece[k].slot);
		g_wallLifts[sc.lift] = WallLift();
		g_spareWallLifts.push_back(sc.lift);
	}
	sc = SegCache();
}

// [Doruk-Aksoy] Room for the sectors and sides a change added, as AllocForLevel leaves them.
static void GrowForPatch(const leveledit::LevelPatch &patch)
{
	const unsigned hadSectors = g_sectorDirty.Size(), hadSides = g_sideDirty.Size();
	g_sectorDirty.Resize((unsigned)numsectors);
	g_sectorPlacement.Resize((unsigned)numsectors);
	g_sectorSegs.Resize((unsigned)numsectors);
	const bool looks = g_lastLook.Size() == hadSectors;
	if (looks)
	{
		g_lastLook.Resize((unsigned)numsectors);
		g_lastControl.Resize((unsigned)numsectors);
		g_sectorFaces.Resize((unsigned)numsectors);
	}
	const auto takeSector = [looks](int i)
	{
		g_sectorDirty[i] = ShapeChanges(sectors[i]);
		g_sectorPlacement[i] = PlacementChanges(sectors[i]);
		if (!looks) return;
		g_lastLook[i] = LookOf(sectors[i]);
		g_lastControl[i] = ControlLookOf(sectors[i]);
		g_sectorFaces[i] = FaceChanges(sectors[i]);
	};
	for (int i = (int)hadSectors; i < numsectors; i++) takeSector(i);
	for (int i : patch.madeSectors) takeSector(i);
	g_sideDirty.Resize((unsigned)numsides);
	const bool baked = g_sideBaked.Size() == hadSides;
	if (baked) { g_sideBaked.Resize((unsigned)numsides); g_sideBakedValid.Resize((unsigned)numsides); }
	g_sideOwner.Resize((unsigned)numsides);
	for (int i = (int)hadSides; i < numsides; i++)
	{
		g_sideDirty[i] = sides[i].rcShape;
		if (baked) g_sideBakedValid[i] = false;
		g_sideOwner[i] = -1;
	}
}

// [Doruk-Aksoy] Each changed side's walls handed from the seg that baked them to the one that does now, so they are written over where they lie in the mesh.
static void PatchWalls(const leveledit::LevelPatch &patch)
{
	GrowForPatch(patch);
	// [Doruk-Aksoy] A side whose walls the same seg bakes between the same sectors stays as it is filed.
	std::vector<int> rehomed, owners;
	g_sideStood.resize((size_t)numsides);
	for (int i : patch.sides)
	{
		const side_t &side = sides[i];
		int owner = -1;
		for (int k = 0; k < side.numsegs; k++)
		{
			const int seg = int(side.segs[k] - segs);
			if (owner < 0 || seg < owner) owner = seg;
		}
		const sector_t *const front = owner >= 0 ? segs[owner].frontsector : NULL, *const back = owner >= 0 ? segs[owner].backsector : NULL;
		if (owner >= 0 && owner == g_sideOwner[i] && front != NULL && g_sideStood[i].front == int(front - sectors) &&
			g_sideStood[i].back == (back != NULL ? int(back - sectors) : -1))
			continue;
		rehomed.push_back(i);
		owners.push_back(owner);
	}
	std::vector<SegCache> held(rehomed.size());
	std::unordered_set<int> movedSegs;
	std::vector<int> near = patch.sectors;
	const auto nearSectors = [&near](int side)
	{
		const line_t *const line = sides[side].linedef;
		for (const sector_t *s : { line->frontsector, line->backsector }) if (s != NULL) near.push_back(int(s - sectors));
	};
	for (size_t i = 0; i < rehomed.size(); i++)
	{
		const int owner = g_sideOwner[rehomed[i]];
		if (owner < 0) continue;
		held[i] = g_cache[owner];
		g_cache[owner] = SegCache();
		movedSegs.insert(owner);
		nearSectors(rehomed[i]);
	}
	std::sort(near.begin(), near.end());
	near.erase(std::unique(near.begin(), near.end()), near.end());
	for (int s : near)
	{
		TArray<int> &list = g_sectorSegs[s];
		unsigned kept = 0;
		for (unsigned k = 0; k < list.Size(); k++) if (movedSegs.count(list[k]) == 0) list[kept++] = list[k];
		list.Resize(kept);
	}
	for (size_t i = 0; i < rehomed.size(); i++)
	{
		const int owner = owners[i];
		g_sideOwner[rehomed[i]] = owner;
		if (owner < 0) { DropSeg(held[i]); continue; }
		g_cache[owner] = held[i];
		const sector_t *const front = segs[owner].frontsector, *const back = segs[owner].backsector;
		if (front != NULL) g_sectorSegs[int(front - sectors)].Push(owner);
		if (back != NULL && back != front) g_sectorSegs[int(back - sectors)].Push(owner);
	}
	if (!g_enabled) return;
	g_owedSides.insert(g_owedSides.end(), patch.sides.begin(), patch.sides.end());
	g_owedSectors.insert(g_owedSectors.end(), patch.sectors.begin(), patch.sectors.end());
	// [Doruk-Aksoy] A wall's ends are split at the heights of the sectors meeting there.
	for (const leveledit::PatchCorner &c : patch.corners)
		for (int line : c.lines)
			for (const side_t *side : lines[line].sidedef)
			{
				if (side == NULL) continue;
				g_owedSides.push_back(int(side - sides));
				g_sideStood[side - sides].points = WallPoints();
			}
}

// [Doruk-Aksoy] Whether every plane a sector's walls end at is level.
static bool SectorLevel(const sector_t *s)
{
	if (s == NULL) return true;
	if (zx::fakeflat::ViewDependent(s) || (s->rc.floorplane.a | s->rc.floorplane.b | s->rc.ceilingplane.a | s->rc.ceilingplane.b) != 0) return false;
	if (s->e == NULL) return true;
	const TArray<F3DFloor *> &ff = s->e->rcXFloor.ffloors;
	for (unsigned k = 0; k < ff.Size(); k++)
		if ((ff[k]->top.plane->a | ff[k]->top.plane->b | ff[k]->bottom.plane->a | ff[k]->bottom.plane->b) != 0) return false;
	return true;
}

// [Doruk-Aksoy] What became of a side's walls as its line went elsewhere: the pieces put there, those of them that face another way, and whether that was all but its offsets.
struct SideMove
{
	int side, owner;
	bool stays, scrolls;
	unsigned moved, turned;
	float x, z;
};
static_assert(kMaxMapPieces <= 32, "a side's pieces fit SideMove's bits");

// [Doruk-Aksoy] A side's walls put where its line went, with nothing else of them worked out, on any thread since no two sides share a piece; false when they need a bake.
static bool PlaceSide(SideMove &m)
{
	const SegCache &sc = g_cache[m.owner];
	if (!sc.mapBaked || (unsigned)m.side >= g_sideBakedValid.Size() || !g_sideBakedValid[m.side]) return false;
	const seg_t *const seg = &segs[m.owner];
	// [Doruk-Aksoy] A line portal's wall is cut to its far sector, which g_windowWalls files by the seg that baked it.
	if (zx::surfaces::PortalFarSector(seg) != NULL) return false;
	const SideChange look = zx::levelmesh::ComputeSideChange(g_sideBaked[m.side], SideLookOf(sides[m.side]));
	if (look == kSideRebuild || (look == kSideSame && g_sideDirty[m.side] != sides[m.side].rcShape)) return false;
	SideStood &was = g_sideStood[m.side];
	const SideStood now = SideStandsAt(seg);
	const WallMove move = ComputeWallMove(was.points, now.points);
	if (move == kWallChanges || was.front != now.front || was.back != now.back || was.contrast != now.contrast) return false;
	if (move == kWallMoves)
	{
		if (!SectorLevel(seg->frontsector) || !SectorLevel(seg->backsector)) return false;
		ComputeWallFacing(now.points, m.x, m.z);
		for (int k = 0; k < kMaxMapPieces; k++)
		{
			const MeshRange range = sc.pieces[k].range;
			if (range.count == 0) continue;
			const MeshPiece *const p = MeshFindPiece(range.offset);
			if (p == NULL) return false;
			if (p->range.count == 0) continue;
			// [Doruk-Aksoy] A flooded gap shows a plane that lies in the map's own coordinates.
			if (p->flood) return false;
			if (!ComputeMoveVertices(MeshRangeVertices(range), range.count, was.points, now.points)) return false;
			m.moved |= 1u << k;
			if (!ComputeSameFacing(p->normX, p->normZ, m.x, m.z)) m.turned |= 1u << k;
		}
		was.points = now.points;
	}
	m.scrolls = look != kSideSame;
	return true;
}

// [Doruk-Aksoy] Tells the mesh of what PlaceSide moved, also for a side that is baked after all; false when it needs that.
static bool TakeSideMove(const SideMove &m)
{
	for (int k = 0; k < kMaxMapPieces; k++)
	{
		if (!(m.moved >> k & 1)) continue;
		const MeshRange range = g_cache[m.owner].pieces[k].range;
		if (m.turned >> k & 1) MeshTurnRange(range, m.x, m.z);
		else MeshMoveRange(range);
	}
	if (m.moved != 0) ZX_COUNT("mesh/walls_moved", "walls", 1);
	return m.stays && (!m.scrolls || RescrollSide(m.side));
}

void PatchLevel(const leveledit::LevelPatch &patch)
{
	if (g_cache.Size() != (unsigned)numsegs || g_sideOwner.Size() == 0) return;
	PatchWalls(patch);
	PatchFlats(patch);
	g_changedNodes.insert(g_changedNodes.end(), patch.nodes.begin(), patch.nodes.end());
	g_owed = g_enabled;
}

// [Doruk-Aksoy] What is owed made, the sides whose textures changed joining those the fills read again.
static void BakeOwed(TArray<int> &fillSides)
{
	if (!g_owed) return;
	ZX_ZONE("mesh/patched");
	g_owed = false;
	const MeshRoomScope roomy;
	{
		ZX_ZONE("mesh/patched_walls");
		std::sort(g_owedSides.begin(), g_owedSides.end());
		g_owedSides.erase(std::unique(g_owedSides.begin(), g_owedSides.end()), g_owedSides.end());
		static std::vector<SideMove> moves;
		moves.clear();
		for (int side : g_owedSides)
		{
			const int owner = SideOwnerSeg(side);
			if (owner >= 0) moves.push_back({ side, owner, false, false, 0, 0, 0.f, 0.f });
		}
		auto place = [](int lo, int hi, int) { for (int i = lo; i < hi; i++) moves[i].stays = PlaceSide(moves[i]); };
		zx::jobs::ParallelChunksHere((int)moves.size(), 32, place);
		for (const SideMove &m : moves)
		{
			const int side = m.side, owner = m.owner;
			if (!TakeSideMove(m))
			{
				RebakeChangedSeg(owner, true);
				g_sideStood[side] = SideStandsAt(&segs[owner]);
			}
			// [Doruk-Aksoy] Its walls are as it is now, so the sweep has nothing more to do for it.
			if (!ComputeTakeChange(g_sideDirty[side], sides[side].rcShape)) continue;
			if (zx::levelmesh::SideTexturesChanged(side)) fillSides.Push(side);
		}
		g_owedSides.clear();
	}
	BakePatchedFlats();
	// [Doruk-Aksoy] Nor for a sector whose planes only went along.
	for (int s : g_owedSectors)
		if (g_sectorPlacement[s] != PlacementChanges(sectors[s]) && zx::levelmesh::SectorFlatsFresh(s)) g_sectorPlacement[s] = PlacementChanges(sectors[s]);
	g_owedSectors.clear();
}

// [rc4l] Re-bakes from the map every seg and flat of a sector whose look changed, visible or not, so a moved far face never keeps its old quad.
void InvalidateMovedSectors(const WalkedThisFrame *walked)
{
	g_movedThisFrame = 0;
	cycle_t invalClock; invalClock.Reset(); invalClock.Clock();
	g_invalFrames++;
	if ((int)g_lastLook.Size() != numsectors) KeepBakedLooks();
	if (!g_enabled || g_sectorDirty.Size() == 0) return;
	// [rc4l] r_seamless reshapes every wall's fan, so a change bakes the level's walls again.
	if (g_bakedSeamless != (bool)r_seamless) BakeLevelFromMap();
	// [rc4l] So does a light setting (r_lightmode, r_fogmode and the rest), which a surface lit from the sector light table follows by itself and one baked keeps until it is baked again.
	if (!zx::levelmesh::ComputeSameLevelShading(g_bakedShading, RenderShadingEnv(false)))
	{
		zx::levelmesh::NoteLevelShadeChanged();
		BakeLevelFromMap();
		for (int i = 0; i < numsectors; i++) RebakeSectorFlats(i);
	}
	// [rc4l] GL's missing-texture fills hang on the heights and textures round them, so a move or a texture change works them out again below.
	TArray<int> fillMoved, fillSides;
	BakeOwed(fillSides);
	// [rc4l] With the walks' lists only what they reached is looked at, and the rest stays dirty until a walk reaches it.
	const int sectorCount = walked != NULL ? walked->sectorCount : numsectors;
	const int sideCount = walked != NULL ? walked->sideCount : numsides;
	g_bakePass = ++g_bakePassSerial;
	{ ZX_ZONE("mesh/inval_sectors"); for (int k = 0; k < sectorCount; k++) InvalidateSector(walked != NULL ? walked->sectors[k] : k, fillMoved); }
	{ ZX_ZONE("mesh/inval_sides"); for (int k = 0; k < sideCount; k++) InvalidateSide(walked != NULL ? walked->sides[k] : k, fillSides); }
	{ ZX_ZONE("mesh/inval_faces"); for (int k = 0; k < sectorCount; k++) InvalidateFaces(walked != NULL ? walked->sectors[k] : k); }
	{ ZX_ZONE("mesh/replace_flats"); for (int k = 0; k < sectorCount; k++) ReplaceSectorFlats(walked != NULL ? walked->sectors[k] : k); }
	if (fillMoved.Size() > 0 || fillSides.Size() > 0) { ZX_ZONE("mesh/fake_planes"); zx::levelmesh::RefreshFakePlanes(fillMoved, fillSides); }
	{ ZX_ZONE("mesh/settle_walls"); SettleLiftedWalls(); }
	g_bakePass = 0;
	invalClock.Unclock();
	g_invalMs += invalClock.TimeMS();
	g_invalMsLast = invalClock.TimeMS();
	g_sectorsLast = g_movedThisFrame;
}

// [rc4l] Read-only views of one seg's cache state, for fua_line_mesh. The cache array is file-static
// on purpose; exposing two getters beats exporting the storage.
void GetSegMeshInfo(int segIndex, int &pieces, int &baked)
{
	pieces = baked = 0;
	if (segIndex < 0 || (unsigned)segIndex >= g_cache.Size()) return;
	pieces = g_cache[segIndex].pieceCount;
	baked  = g_cache[segIndex].bakedCount;
}

// [rc4l] The light-list entry a baked slot took its light from, or -1 for the wall's own light.
int GetSegBandLight(int segIndex, int piece)
{
	if (segIndex < 0 || (unsigned)segIndex >= g_cache.Size() || piece < 0 || piece >= kMaxMapPieces) return -1;
	return g_cache[segIndex].bandLight[piece];
}

void GetSegPieceRange(int segIndex, int piece, unsigned int &offset, unsigned int &count)
{
	offset = count = 0;
	if (segIndex < 0 || (unsigned)segIndex >= g_cache.Size()) return;
	if (piece < 0 || piece >= kMaxMapPieces) return;
	offset = g_cache[segIndex].pieces[piece].range.offset;
	count  = g_cache[segIndex].pieces[piece].range.count;
}

}} // namespace zx::levelmesh

// [rc4l] fua_mesh_rebuild -- the level mesh dropped and baked again from the map, walls and planes, for comparing what was kept up to date against it.
DIAG_ONLY_CCMD( fua_mesh_rebuild )
{
	if (!zx::levelmesh::Enabled())
	{
		Printf("fua_mesh_rebuild: the level mesh is kept only once the Vulkan backend has drawn a level\n");
		return;
	}
	zx::levelmesh::InvalidateAll();
	const int built = zx::levelmesh::BakeLevelFromMap();
	const int flats = zx::levelmesh::BakeFlatsFromMap();
	Printf("fua_mesh_rebuild: %d wall parts and %d planes built from the map\n", built, flats);
}

// [rc4l] The flat cache, which had no cache at all until it was measured: every visible flat was rebuilt from scratch every frame, 3406 times a frame on Sunder MAP16.

//==========================================================================
//
// fua_line_mesh <linedef>
//
// [rc4l] What the MESH holds for one linedef, as opposed to what the screen shows.
//
// A door that stayed shut in the Vulkan view while GL showed it open produced three plausible
// theories -- stale piece map, uncollapsed slot, cache hit that should have missed -- and screenshots
// could not tell them apart, because every one of them looks like "the old door". The heights of the
// baked vertices settle it in one line: if the mesh still spans the closed door, the bake never ran;
// if it does not, the bake ran and the backend is drawing something else.
//
//==========================================================================

DIAG_ONLY_CCMD( fua_line_mesh )
{
	if ( lines == NULL || argv.argc( ) < 2 )
	{
		Printf( "usage: fua_line_mesh <linedef index>\n" );
		return;
	}
	const int want = atoi( argv[1] );
	if ( want < 0 || want >= numlines ) { Printf( "no such line\n" ); return; }

	int nv = 0;
	const zx::levelmesh::MeshVertex *verts = zx::levelmesh::MeshVertexData( nv );
	int found = 0;
	for ( int i = 0; i < numsegs; i++ )
	{
		if ( segs[i].linedef == NULL || int( segs[i].linedef - lines ) != want ) continue;
		found++;
		int pieces = 0, baked = 0;
		zx::levelmesh::GetSegMeshInfo( i, pieces, baked );
		Printf( "seg %d: %d pieces (%d baked last time)\n", i, pieces, baked );
		// [rc4l] A map-baked seg keeps its geometry in the baked slots, not the captured pieces, so list whichever it has.
		const int listed = ( pieces > baked ) ? pieces : baked;
		for ( int k = 0; k < listed; k++ )
		{
			unsigned off = 0, cnt = 0;
			zx::levelmesh::GetSegPieceRange( i, k, off, cnt );
			if ( cnt == 0 ) continue;
			float lo[3] = { 1e9f, 1e9f, 1e9f }, hi[3] = { -1e9f, -1e9f, -1e9f };
			for ( unsigned v = 0; v < cnt && off + v < (unsigned)nv; v++ )
			{
				const float at[3] = { verts[off + v].x, verts[off + v].y, verts[off + v].z };
				for ( int a = 0; a < 3; a++ ) { if ( at[a] < lo[a] ) lo[a] = at[a]; if ( at[a] > hi[a] ) hi[a] = at[a]; }
			}
			// [Doruk-Aksoy] Where the piece lies as well as its heights, to tell a wall baked at a stale place.
			Printf( "   piece %d: range %u+%u, x %.1f..%.1f, y %.1f..%.1f, z %.1f..%.1f, band light %d\n", k, off, cnt, lo[0], hi[0], lo[1], hi[1], lo[2], hi[2],
				zx::levelmesh::GetSegBandLight( i, k ) );
		}
	}
	if ( found == 0 ) Printf( "line %d has no segs\n", want );
}
