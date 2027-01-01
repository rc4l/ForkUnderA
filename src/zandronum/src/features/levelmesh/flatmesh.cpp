// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <algorithm>
#include <climits>
#include <cstddef>
#include <unordered_map>
#include <vector>
#include <unordered_set>
#include <cmath>   // [Doruk-Aksoy] std::sqrt, a sky quad's length
#include "features/fakeflat/fakeflat.h"   // [rc4l] TransferSector, ViewDependent
#include "features/surfaces/planeuv.h"   // [rc4l] PlaneUVFor
#include "features/levelmesh/flatmesh.h"
#include "features/levelmesh/captureshading.h"   // [rc4l] CaptureShading, the light model for a GL colormap
#include "features/hwrender/computation/lightside_compute.h"   // the plane bake, tested off-engine
#include "features/levelmesh/staticmesh.h"
#include "features/levelmesh/modelmesh.h"
#include "features/levelmesh/fakeplanes.h"   // [rc4l] GL's missing-texture fills, baked as fake planes
#include "features/levelmesh/wallcache.h"
#include "features/jobs/jobs.h"
#include "features/level-edit/levelfollow.h"
#include "features/level-patch/levelpatch.h"
#include "features/levelmesh/computation/wallcache_compute.h"   // [rc4l] ComputeScrollInRange    // [rc4l] RebakeTransferSegs, for a view area change
#include "features/levelmesh/computation/wallbatch_compute.h"
#include "features/levelmesh/computation/flatmesh_compute.h"
#include "features/levelmesh/computation/meshmove_compute.h"   // [Doruk-Aksoy] the flats of what a change moved whole
#include "features/levelmesh/computation/slabfaces_compute.h"   // [Doruk-Aksoy] ComputeSlabFaces
#include "features/levelmesh/computation/lift_compute.h"   // [Doruk-Aksoy] the lift table flats and walls share
#include "features/hwrender/computation/slot_compute.h"
#include "features/levelmesh/computation/packedcolor_compute.h"
#include "features/horizon/computation/horizon_compute.h"

#include "r_defs.h"
#include "r_state.h"
#include "features/stackportals/stackportals.h"   // [rc4l] FPortal
#include "features/surfaces/sectorplane.h"   // [rc4l] GLSectorPlane
#include "features/materials/materials.h"
#include "tarray.h"
#include "p_3dfloors.h"   // F3DFloor
#include "p_lnspec.h"   // [Doruk-Aksoy] Line_Mirror
#include "features/gamecopy/actors.h"   // [Doruk-Aksoy] where a voted skybox stands, for fua_sky_quads
#include "features/gamecopy/xfloors.h"   // [rc4l] the copied 3D floors and light lists
#include "r_sky.h"   // skyflatnum
#include "features/nodeholes/nodeholes.h"   // [Doruk-Aksoy] FillFor
#include "features/rendersettings/rendersettings.h"   // [rc4l] the render settings it reads
#include "features/fakeflat/fakeflat.h"   // [rc4l] gl_FakeFlat
#include "c_dispatch.h"   // CCMD, for fua_sprite_sweep
#include "c_cvars.h"
#include "features/telemetry/telemetry.h"   // [Doruk-Aksoy] ZX_COUNT, the flats lifted and rebuilt
#include "r_utility.h"   // R_PointInSubsector, for PieceStackId
#include "d_player.h"    // players, for the viewer a mirror walk draws
#include "doomstat.h"    // consoleplayer
#include "features/udmf-keys/udmfcolors.h"   // [Doruk-Aksoy] a surface's UDMF colours


// [rc4l] The sky as SURFACES that write depth, rather than a background painted first and drawn
// over. Off restores the old behaviour. See docs/skybleed-scope.md.
// [rc4l] The sky as SURFACES that write depth, taken from GL, rather than a background painted
// first and drawn over. It cuts the sky at the horizon, which is what removes the bright streak
// along the waterline: measured 3.86 against GL 1.21 on that row, where the background blit
// reads 30+. Off restores the old behaviour. See docs/skybleed-scope.md.
CVAR(Bool, fua_mesh_sky, true, CVAR_ARCHIVE | CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)

EXTERN_CVAR(Bool, fua_mesh_rescroll)
EXTERN_CVAR(Bool, fua_mesh_liftflats)

// [rc4l] The most corners a flat's fan has, GLWall::MAX_BATCH_FAN_VERTICES as GL caps it.
static const int kMaxFanVertices = 128;

namespace zx { namespace levelmesh {

// [rc4l] How many flats were shifted in place rather than rebuilt, which fua_levelmesh_stats prints.
static int g_flatRescrolls = 0;
int GetFlatRescrolls() { return g_flatRescrolls; }

// [rc4l] Keyed on (subsector, plane) so a subsector's floor and ceiling are each baked once. The
// range is kept so a re-bake at the same size overwrites in place, exactly like the wall path --
// which is what stops a moving sector from growing the buffer forever.
struct FlatKey
{
	const subsector_t *sub;
	bool ceiling;
	// [rc4l] The plane's own sector, which for a 3D floor is its MODEL sector.
	//
	// Keying on (subsector, ceiling) alone gives one slot per subsector per side, and a sector with
	// 3D floors draws several planes through the same subsector -- its own floor plus a top and a
	// bottom for every 3D floor above it. They all landed in that one slot and overwrote each other,
	// so only whichever drew last survived. dbab01 has 138 such sectors and 276 3D-floor planes.
	//
	// The model sector is the right discriminator rather than the plane's height: a 3D floor used as
	// a lift changes height every tic, and keying on that would allocate a fresh range per frame and
	// run the arena away.
	const sector_t *model;
	// Which plane OF that model sector: a 3D floor's top and bottom share the model, so the model
	// alone still collides and the surface flickers between the two textures.
	int whichPlane;
	MeshRange range;
	// [rc4l] Next slot for the same subsector. See g_flatHead.
	int next;
	bool fake;   // [rc4l] another sector's plane GL's missing-texture fill draws here, squashed when the fill moves away

	// [rc4l] Everything the stored geometry and the stored piece were built from.
	//
	// Walls have had a cache since the beginning; flats never got one, so every visible flat was
	// rebuilt from scratch every frame -- its vertices recomputed, its UVs run through a rotation,
	// its triangles restaged and memcpy'd into the mesh. Sunder MAP16 does that 3406 times a frame.
	//
	// A floor changes when it MOVES, when its texture animates, or when the light on it changes.
	// The rest of the time the answer is the one already in the buffer.
	FlatStamp stamp;
	bool stamped;
	bool scrolled;   // [rc4l] the piece carries a scroll from the offsets in stamp, which are the ones its vertices were baked with
	bool lifts;      // [Doruk-Aksoy] its vertices were baked on a plane the scene shader lifts them from by its lift table entry
	int liftSlot;    // [Doruk-Aksoy] its entry in the lift table, -1 before it first needs one
	int fan = 0;     // [Doruk-Aksoy] the corners its vertices fan out, 0 when they fill a hole beside it too
	const F3DFloor *rover = NULL;   // [Doruk-Aksoy] the 3D floor whose face it is, perhaps gone since
};
static TArray<FlatKey> g_flats;

// [Doruk-Aksoy] The level's lift table, which flats and walls share.
static LiftTable g_lifts;
LiftTable &LevelLifts() { return g_lifts; }

// [rc4l] Which slots belong to which subsector, so finding one is not a walk of all of them.
//
// This lookup was a linear scan over every flat in the level, run once per flat per FRAME. That is
// quadratic in a quantity Sunder MAP10 puts at 3069, and it was costing 4.7 ms a frame -- more than
// the entire stock GL frame it was riding on. Nothing in the picture said so: the time sat inside
// the flat render clock, which reads as "flats are expensive" rather than "our capture is".
//
// A subsector holds a handful of planes -- its own floor and ceiling plus two per 3D floor above it
// -- so a head index per subsector and a chain through the slots turns the walk into a few steps.
static TArray<int> g_flatHead;
// [Doruk-Aksoy] Slots of subsectors a change of the geometry took away, their ranges kept for the next flat of the same plane, slots with nothing, and the subsectors owed a bake.
static std::vector<int> g_looseFlats, g_emptyFlats, g_owedFlats;
// [Doruk-Aksoy] The subsectors whose flats only went along with a change, and by subsector the last sweep that baked or moved its flats.
static std::vector<int> g_movedFlats, g_flatSweep;
static int g_flatSweeps = 0;
// [Doruk-Aksoy] How many loose slots are kept from change to change.
static const size_t kLooseFlats = 1024;

// [rc4l] How many registrations are 3D-floor planes rather than a subsector's own floor or ceiling.
// Zero would mean the planes never reach the capture at all, which is a different problem from them
// arriving and overwriting each other -- and the two look identical in a screenshot.
static int g_flat3D = 0, g_flatOwn = 0;
static int g_decalsThisFrame = 0;
int DecalsThisFrame() { return g_decalsThisFrame; }
void ResetDecalCount() { g_decalsThisFrame = 0; }
void GetFlatStats(int &own, int &threeD) { own = g_flatOwn; threeD = g_flat3D; }

void ClearFlats()
{
	g_flat3D = g_flatOwn = 0;
	ClearFakePlanes();

	// [rc4l] Give the ranges back before forgetting the keys that own them.
	//
	// Clearing the key table alone forgets WHERE each flat lives without telling the mesh, so the
	// next registration misses its key, MeshStore bump-allocates a fresh range, and
	// MeshRegisterPiece -- which dedupes by range OFFSET -- appends a second piece instead of
	// replacing the first. The old piece is still in the list and still points at valid geometry, so
	// every re-registered flat ends up drawn twice, coplanar with itself.
	//
	// Two identical copies are invisible: same texture, same light, same depth. They appear the
	// moment the copies are shaded DIFFERENTLY -- which is what a dynamic light does -- and then the
	// pair fights for the depth buffer in bands following the contours of constant depth. On a floor
	// seen from above those contours are horizontal, which is why it was reported as horizontal
	// stripes across a lit floor, and only ever under a light.
	//
	// InvalidateAll calls this and the old gl_wallmesh toggle called InvalidateAll, so the world's
	// flats were duplicated on every toggle -- including every time a test harness set gl_wallmesh 1.
	for (unsigned i = 0; i < g_flats.Size(); i++) { MeshRetireRange(g_flats[i].range); ComputeFreeLift(g_lifts, g_flats[i].liftSlot); }
	g_flats.Clear();
	g_looseFlats.clear();
	g_emptyFlats.clear();
	g_owedFlats.clear();
	g_movedFlats.clear();
	// The chains point into the table that was just emptied.
	for (unsigned i = 0; i < g_flatHead.Size(); i++) g_flatHead[i] = -1;
}

int FlatPieceCount() { return (int)g_flats.Size(); }

// [rc4l] Read the captured flats, so a derivation can be checked against them.
//
// features/surfaces works out where a plane is from the map; this is what the capture recorded for
// the same plane. Comparing the two on real levels is the only honest way to promote one over the
// other, and it is read-only -- the verifier looks, it never bakes.
bool CachedFlat(int index, const subsector_t **sub, bool *ceiling, const sector_t **model,
	int *whichPlane, MeshRange *range)
{
	if ((unsigned)index >= g_flats.Size()) return false;
	const FlatKey &k = g_flats[index];
	if (sub) *sub = k.sub;
	if (ceiling) *ceiling = k.ceiling;
	if (model) *model = k.model;
	if (whichPlane) *whichPlane = k.whichPlane;
	if (range) *range = k.range;
	return true;
}

// [rc4l] What a flat is MADE OF, separated from where those values came from.
//
// The fields are named after GLFlat's so the storing half below reads unchanged, which is the point:
// the map-driven bake fills exactly the same set and the code that turns them into geometry does not
// get written a second time. Everything here except the material and the dynamic light index is map
// data -- a sector's plane, its offsets, its scale, its rotation, its light.
struct FlatSource
{
	GLSectorPlane plane;
	float         dz;
	const void   *gltexture;   // [rc4l] a features/materials MaterialRef
	int           light;   // [rc4l] its light level
	FColormap     Colormap;
	float         alpha;
	ERenderStyle  renderstyle;
	int           mMeshLightIndex;
	const sector_t *mMeshModel;
	int           mMeshWhichPlane;
	int           mirrorSector = -1;   // [rc4l] see MeshPiece::mirrorSector
	bool          mirrorCeiling = false;
	bool          fake = false;        // [rc4l] see FlatKey::fake
	const F3DFloor *rover = NULL;      // [Doruk-Aksoy] see FlatKey::rover
	SectorLightRef lightFrom;          // [rc4l] the sector plane that lights it, for the sector light table, or sector -1
	zx::udmfkeys::SurfaceColors colors = { 0xffffffu, 0xffffffu, 0u };   // [Doruk-Aksoy] its UDMF material colours, none by default
};

// [Doruk-Aksoy] A slot for a new flat: a loose one of its plane, whose range and batch it takes over, else an empty one, else another.
static int TakeFlatSlot(const FlatKey &k)
{
	for (size_t i = g_looseFlats.size(); i-- > 0;)
	{
		const int at = g_looseFlats[i];
		FlatKey &loose = g_flats[at];
		if (loose.model != k.model || loose.whichPlane != k.whichPlane || loose.ceiling != k.ceiling) continue;
		g_looseFlats[i] = g_looseFlats.back();
		g_looseFlats.pop_back();
		const MeshRange range = loose.range;
		const int lift = loose.liftSlot;
		loose = k;
		loose.range = range;
		loose.liftSlot = lift;
		return at;
	}
	if (g_emptyFlats.empty()) return (int)g_flats.Push(k);
	const int at = g_emptyFlats.back();
	g_emptyFlats.pop_back();
	g_flats[at] = k;
	return at;
}

static void StoreFlat(const FlatSource &flat, subsector_t *sub, bool ceiling)
{
	if (sub == NULL || sub->numlines < 3) return;
	if (flat.gltexture == NULL) return;
	// [rc4l] The subsector's own plane, by its sector or the render sector the bake draws it with, rather than a 3D floor's.
	const bool own = ComputeIsOwnFlat(flat.mMeshModel != NULL ? flat.mMeshModel->sectornum : -1,
		sub->sector != NULL ? sub->sector->sectornum : -1, sub->render_sector != NULL ? sub->render_sector->sectornum : -1);
	if (own) g_flatOwn++;
	else g_flat3D++;

	// The subsector's own chain, not every flat in the level.
	const int subIndex = (int)(sub - subsectors);
	if ((unsigned)subIndex >= g_flatHead.Size())
	{
		const unsigned was = g_flatHead.Size();
		g_flatHead.Resize((unsigned)numsubsectors > 0 ? (unsigned)numsubsectors : (unsigned)subIndex + 1);
		for (unsigned i = was; i < g_flatHead.Size(); i++) g_flatHead[i] = -1;
	}

	FlatKey *slot = NULL;
	for (int i = g_flatHead[subIndex]; i >= 0; i = g_flats[i].next)
		if (g_flats[i].ceiling == ceiling && g_flats[i].model == flat.mMeshModel &&
			g_flats[i].whichPlane == flat.mMeshWhichPlane)
		{ slot = &g_flats[i]; break; }
	if (slot == NULL)
	{
		FlatKey k;
		k.sub = sub;
		k.ceiling = ceiling;
		k.model = flat.mMeshModel;
		k.whichPlane = flat.mMeshWhichPlane;
		k.range.offset = 0;
		k.range.count = 0;
		k.next = g_flatHead[subIndex];
		k.stamped = false;
		k.scrolled = false;
		k.fake = flat.fake;
		k.lifts = false;
		k.liftSlot = -1;
		const int pushed = TakeFlatSlot(k);
		g_flatHead[subIndex] = pushed;
		slot = &g_flats[pushed];
	}
	slot->rover = flat.rover;


	// [rc4l] Has anything this flat is made of actually changed?
	//
	// Everything below rebuilds the surface from scratch: a vertex per edge, a rotation per vertex,
	// a triangle fan staged and copied into the mesh, then a piece rebuilt and re-registered. A floor
	// changes when it moves, when its texture animates, or when the light on it changes -- and the
	// rest of the time all of that arrives at the bytes already sitting in the buffer.
	FlatStamp now;
	{
		const secplane_core_t &pl = flat.plane.plane;
		now.pa = pl.a.Raw(); now.pb = pl.b.Raw(); now.pc = pl.c.Raw(); now.pd = pl.d.Raw();
		now.dz = flat.dz;
		now.xoffs = flat.plane.xoffs.Raw(); now.yoffs = flat.plane.yoffs.Raw();
		now.xscale = flat.plane.xscale.Raw(); now.yscale = flat.plane.yscale.Raw();
		now.angle = flat.plane.angle;
		now.material = flat.gltexture;
		now.baseTex = TexMan[flat.plane.texture];
		now.lightLevel = flat.light;
		now.extraLight = getExtraLight();
		now.lightColor = flat.Colormap.LightColor.d;
		now.fadeColor = flat.Colormap.FadeColor.d;
		now.desaturation = flat.Colormap.desaturation;
		now.blendFactor = flat.Colormap.blendfactor;
		now.fogDensity = flat.Colormap.fogDensity;
		now.alpha = FLOAT2FIXED(flat.alpha);
		now.renderStyle = (int)flat.renderstyle;
		now.shadeGeneration = LevelShadeGeneration();
	}
	// [Doruk-Aksoy] A flat only rises or falls in the height table, sloped or translucent too, since rebuilding every flat of ZDCMP2's moving floors each frame was most of their cost; a reflective one is drawn again from its vertices.
	const bool liftsNow = flat.mirrorSector < 0 && flat.plane.plane.c != 0;
	bool lifted = false;
	FlatChange change = ComputeFlatChangeLifted(slot->stamped && slot->range.count > 0, slot->stamp, now, slot->scrolled,
		slot->lifts && liftsNow && fua_mesh_liftflats, slot->lifts && ComputeLiftAway(g_lifts, slot->liftSlot), lifted);
	const long long bakedD = slot->stamp.pd;
	if (lifted)
	{
		ComputeSetLift(g_lifts, slot->liftSlot, ComputeFlatLift(0.f, (float)ComputeFlatShift(slot->stamp, now)));
		ZX_COUNT("mesh/flats_lifted", "flats", 1);
	}
	// [rc4l] A scroll is where the plane maps the origin under the offsets now, less under the baked ones, and one a float cannot carry goes back into the vertices.
	float scrollU = 0.f, scrollV = 0.f;
	if (change == kFlatRescroll)
	{
		PlaneUVTransform t;
		zx::surfaces::PlaneUVFor(flat.plane, flat.gltexture, t);
		PlaneUVTransform t0 = t;
		t0.xoffs = FIXED2FLOAT(fixed_t::FromRaw(slot->stamp.xoffs));
		t0.yoffs = FIXED2FLOAT(fixed_t::FromRaw(slot->stamp.yoffs));
		float u1, v1, u0, v0;
		ComputePlaneUV(0.f, 0.f, t, u1, v1);
		ComputePlaneUV(0.f, 0.f, t0, u0, v0);
		scrollU = u1 - u0;
		scrollV = v1 - v0;
		if (!fua_mesh_rescroll || !ComputeScrollInRange(scrollU, scrollV)) { change = kFlatRebuild; scrollU = scrollV = 0.f; }
	}
	if (change == kFlatSame)
	{
		// The piece is still in the mesh's list from the last time it was registered -- pieces are
		// keyed by range offset and replaced rather than appended, so nothing needs saying again.
		return;
	}
	const bool facesDown = ComputeFlatWindingReversed(ceiling);
	if (change == kFlatRescroll) g_flatRescrolls++;
	else if (change != kFlatReshade)
	{
		// [rc4l] Cap matches the wall path's staging array; a subsector with more edges than this is
		// vanishingly rare and is simply left to the GL renderer.
		static MeshVertex fan[kMaxFanVertices];
		static std::vector<MeshVertex> tris;
		const int n = (int)sub->numlines;
		if (n > kMaxFanVertices) return;

		// Mirrors GLFlat::DrawSubsector for the positions, and gl_SetPlaneTextureRotation for the texture
		// coordinates -- which this used to skip entirely, baking the bare (x/64, -y/64) that is only
		// right for an unoffset, unscaled, unrotated 64x64 flat.
		const secplane_core_t &p = flat.plane.plane;
		const bool sloped = (p.a | p.b) != 0;
		const float zc = sloped ? 0.0f : (FIXED2FLOAT(p.Zat0()) + flat.dz);

		PlaneUVTransform uvt;
		zx::surfaces::PlaneUVFor(flat.plane, flat.gltexture, uvt);

		const auto place = [&](MeshVertex &to, float x, float y)
		{
			to.x = x;
			to.y = y;
			to.z = sloped ? (float)(p.ZatPoint(x, y) + flat.dz) : zc;
			ComputePlaneUV(x, y, uvt, to.u, to.v);
		};
		for (int k = 0; k < n; k++) place(fan[k], sub->firstline[k].v1->fx, sub->firstline[k].v1->fy);

		const int triVerts = ComputeFanTriangleVertexCount(n);
		if (triVerts <= 0) return;
		// [rc4l] Wind a surface seen from below the other way round, so back-face culling keeps it.
		//
		// A subsector's vertices come in one fixed order, so a floor and a ceiling built from them have
		// the SAME winding while facing opposite directions -- and a single cull mode then deletes one of
		// them. Enabling culling for the world removed every ceiling in the level.
		//
		// The discriminator is `ceiling`, which is GLFlat's record of which SIDE the surface is being
		// viewed from, and NOT the plane's normal. Using the normal looked more principled and was wrong:
		// a 3D floor's walkable top surface is the control sector's CEILING plane, so its normal points
		// down while the surface is seen from above, and the normal rule culled exactly those. See
		// GLFlat::ProcessSector, which sets ceiling=true for the pass that draws 3D floor faces from
		// below and ceiling=false for the pass that draws them from above.
		tris.resize((size_t)triVerts);
		ComputeFanTriangles(fan, n, facesDown, &tris[0]);
		// [Doruk-Aksoy] And the hole the nodes left beside it, whose triangles run the way its edges do.
		if (const std::vector<zx::nodeholes::HolePoint> *hole = zx::nodeholes::FillFor(subIndex, flat.renderstyle != STYLE_Add && flat.alpha >= 1.f))
			for (size_t v = 0; v + 2 < hole->size(); v += 3)
				for (size_t c = 0; c < 3; c++)
				{
					const zx::nodeholes::HolePoint &at = (*hole)[v + (facesDown ? 2 - c : c)];
					tris.push_back(MeshVertex());
					place(tris.back(), (float)at.x, (float)at.y);
				}

		if (!MeshStore(slot->range, &tris[0], (int)tris.size())) return;
		slot->fan = (int)tris.size() == triVerts ? n : 0;
		ZX_COUNT("mesh/flats_rebuilt", "flats", 1);
		if (liftsNow && slot->liftSlot < 0) slot->liftSlot = ComputeAllocLift(g_lifts);
		slot->lifts = liftsNow && slot->liftSlot >= 0;
		if (slot->lifts) ComputeSetLift(g_lifts, slot->liftSlot, ComputeFlatLift(0.f, 0.f));
	}

	MeshPiece mp;
	mp.range = slot->range;
	mp.material = flat.gltexture;
	mp.dynLightIndex = flat.mMeshLightIndex;
	// [rc4l] Plane normal, mapped into the mesh's (x, z-up, y) space: a secplane is
	// a*x + b*y + c*z + d = 0 with z up, so (a, b, c) becomes (a, c, b) here.
	//
	// Then turned to face the side the surface is SEEN from, which is not always the way its plane
	// points. A 3D floor's underside is the control sector's floor plane, so its normal points up
	// while the surface is looked at from below -- and the backend's dynamic-light side test then
	// finds every light in the room behind it and lights none of them. Same trap as the winding, one
	// step further on, and quieter: a surface facing the wrong way is simply never lit, which looks
	// exactly like a light that is out of range. Measured on dbab02 as a corridor ceiling that took
	// no plasma light at all while GL lit it.
	{
		const secplane_core_t &pl = flat.plane.plane;
		// [rc4l] Baked through lightside_compute, where the derivation is unit-tested against
		// gl_flats.cpp's own form of the same test. The two have to agree exactly, including for a
		// light lying ON the surface, and they did not.
		zx::hwrender::SecPlaneF sp;
		sp.a = FIXED2FLOAT(pl.a); sp.b = FIXED2FLOAT(pl.b);
		sp.c = FIXED2FLOAT(pl.c); sp.d = FIXED2FLOAT(pl.d);
		float n[3];
		zx::hwrender::ComputeMeshPlane(sp, ceiling, n, NULL);
		mp.normX = n[0]; mp.normY = n[1]; mp.normZ = n[2];
	}
	mp.lightLevel = flat.light;
	mp.lightColor = flat.Colormap.LightColor.d;
	mp.fadeColor = flat.Colormap.FadeColor.d;
	// GLFlat::Draw's GLPASS_PLAIN arm, with its `rel = getExtraLight()`.
	CaptureLevelShadingFrom(flat.light, getExtraLight(), flat.Colormap, mp, false, flat.lightFrom);

	// [rc4l] Flats are NOT all opaque, and 3D floors are where that shows.
	//
	// CaptureShading fills in alpha 1 and blend mode 0 because a sector's own floor always is one.
	// A 3D floor is frequently not: dbab01 hangs a translucent metal grate over a lava pit, and
	// baking it opaque drew the grate as solid lava-lit metal or let the lava beneath win outright.
	// The same classification the sprite path uses, for the same reason.
	mp.alpha = flat.alpha;
	// Which side this surface is viewed from. See MeshPiece::facesDown.
	mp.facesDown = facesDown;
	// renderstyle here is an ERenderStyle enum, not an FRenderStyle, so it is compared not inspected.
	mp.blendMode = ComputeSurfaceBlendMode(flat.renderstyle == STYLE_Add, flat.alpha);

	// [rc4l] Base plane texture, so animated flats (nukage, lava, blood) keep flowing.
	//
	// Straight off the plane the engine resolved, NOT re-derived from a sector and a plane index.
	// Deriving it took two wrong answers in a row: first the containing sector's flat, so every 3D
	// floor plane recorded the texture of the floor it hangs over and got repainted with it; then the
	// model sector's, which is wrong for a 3D floor because F3DFloor::top and ::bottom are planerefs
	// that carry their OWN texture and can name a different sector than the rover's model. On dbab02
	// that resolved to the null texture, whose id translates to itself, so the lava under the 3D
	// floor rendered correctly and then never animated again -- while the strip of the same floor
	// outside the 3D floor's footprint animated fine, because that piece took the simple path.
	//
	// plane.texture is what GLFlat::Process itself fed to ValidateTexture, so by construction it is
	// the base id of the texture actually being drawn, in every case, with no cases to enumerate.
	mp.baseTex = TexMan[flat.plane.texture];
	mp.mirrorSector = flat.mirrorSector;
	mp.mirrorCeiling = flat.mirrorCeiling;
	// [rc4l] GLFlat::PutFlat puts a sector's own plane in the solid pass and masks a 3D floor's.
	mp.plain = own;
	mp.scrollU = scrollU;
	mp.scrollV = scrollV;
	CaptureSurfaceColors(flat.colors, mp.tint);
	mp.liftSlot = slot->lifts ? slot->liftSlot : -1;
	mp.linkId = subIndex;
	MeshRegisterPiece(mp);

	// [rc4l] Stamped only now, since an earlier stamp would claim a surface that never made it in, keeping the baked offsets unless they were baked again just now.
	const long long bakedX = slot->stamp.xoffs, bakedY = slot->stamp.yoffs;
	slot->stamp = now;
	if (change != kFlatRebuild) { slot->stamp.xoffs = bakedX; slot->stamp.yoffs = bakedY; }
	// [Doruk-Aksoy] Lifted and not rebuilt, its vertices are still at the height they were baked at.
	if (lifted && change != kFlatRebuild) slot->stamp.pd = bakedD;
	slot->scrolled = scrollU != 0.f || scrollV != 0.f;
	slot->stamped = true;
}

// [rc4l] Flats built from the MAP, with no GLFlat involved.
//
// GLFlat::ProcessSector decides what to draw from where the VIEWER is: a floor only when the plane
// is below the eye, a ceiling only when it is above, a 3D floor's face only from the side it is
// being looked at. That is right for a renderer walking the BSP once a frame and impossible for a
// bake, which has no viewer.
//
// So this emits BOTH sides of everything and lets back-face culling drop the half that is turned
// away -- which is what fua_dg_cull is for, and why a flat's winding is chosen by which side it is
// seen from rather than by its plane's normal. The result is the same set of surfaces GL would have
// produced across a walk that visited the sector from every side.
// [rc4l] planeFrom, when given, is where the plane itself is read (a height transfer's gl_FakeFlat copy), model staying the flat's key.
static void BakeOnePlane(subsector_t *sub, sector_t *model, int whichPlane, bool ceiling,
	int lightlevel, FColormap cm, float alpha, ERenderStyle style, bool reflects = false, bool fake = false, sector_t *planeFrom = NULL,
	const SectorLightRef &lightFrom = SectorLightRef(), const F3DFloor *rover = NULL)
{
	if (model == NULL || sub == NULL) return;
	sector_t *from = planeFrom != NULL ? planeFrom : model;
	FlatSource f;
	f.plane.GetFromCopy(from, whichPlane);
	if (rover != NULL) leveledit::PlaceOnFloor(*rover, model, f.plane.xoffs, f.plane.yoffs, f.plane.angle);   // [Doruk-Aksoy] a 3D floor carried with its sector
	// The sky is not a surface: GLFlat::Process returns before making one, and the sky pass draws it.
	if (f.plane.texture == skyflatnum) return;
	f.gltexture = zx::materials::MaterialForTextureId(f.plane.texture);
	if (f.gltexture == NULL) return;
	// [rc4l] A fullbright flat takes no light from its sector, so it is not lit from the table.
	f.lightFrom = zx::materials::MaterialIsFullbright(f.gltexture) ? SectorLightRef() : lightFrom;
	ApplyFullbright(f.gltexture, cm, lightlevel);
	// GLFlat::Process's own rule, and the reason a transfer-heights door's floor does not z-fight
	// with the one it sits on.
	f.dz = (whichPlane == sector_t::floor && from->transdoor) ? -1.f : 0.f;
	f.light = lightlevel;
	f.Colormap = cm;
	f.alpha = alpha;
	f.renderstyle = style;
	f.mMeshLightIndex = -1;
	f.mirrorSector = reflects ? (int)(model - sectors) : -1;
	f.mirrorCeiling = (whichPlane == sector_t::ceiling);
	f.mMeshModel = model;
	f.mMeshWhichPlane = whichPlane;
	f.fake = fake;
	f.rover = rover;
	// [Doruk-Aksoy] features/udmf-keys: uzdoom@a8e7a7c9c9f6cd372a32ff5cf45ca6b55b24a73d HWFlat's FlatColor and AddColor, the plane's slot of the sector it is read from (a 3D floor face's model, a transfer's copy).
	const unsigned color = zx::udmfkeys::ComputeSpecialColor(zx::udmfkeys::SectorSpecialColor(from, whichPlane));
	f.colors = { color, color, zx::udmfkeys::ComputeAdditiveColor(zx::udmfkeys::SectorAdditiveColor(from, whichPlane)) };
	StoreFlat(f, sub, ceiling);
}

void ApplyFullbright(zx::materials::MaterialRef mat, FColormap &cm, int &lightLevel)
{
	if (!zx::materials::MaterialIsFullbright(mat)) return;
	cm.LightColor.r = cm.LightColor.g = cm.LightColor.b = 0xff;
	lightLevel = 255;
}

// One face of a 3D floor, by GLFlat::SetFrom3DFloor's rule with the viewer test taken out.
static void Bake3DFace(subsector_t *sub, sector_t *real, F3DFloor *rover, bool top, bool ceiling)
{
	F3DFloor::planeref &pr = top ? rover->top : rover->bottom;
	if (pr.copied) return;
	// [rc4l] Lit by which plane it is, not by which way it faces: the water's underside reading the light under it came out the script's blue.
	const FFFaceLight fl = ComputeFFFaceLight(top, ceiling, (rover->flags & FF_FOG) != 0, (rover->flags & FF_FIX) != 0);
	lightlist_t *light = zx::gamecopy::GetPlaneLight(real, *pr.plane, fl.lightBelow);
	int lightlevel = *light->p_lightlevel;

	FColormap cm;
	cm.FromSector(real->rc);
	if (rover->flags & FF_FOG) cm.LightColor = (light->extra_colormap)->Fade;
	else cm.CopyLightColor(light->extra_colormap);
	// ProcessSector overrides the fade with the sector's own for every 3D floor face it puts.
	cm.FadeColor = real->rc.ColorMap->Fade;

	float alpha = rover->alpha / 255.0f;
	ERenderStyle style = (rover->flags & FF_ADDITIVETRANS) ? STYLE_Add : STYLE_Translucent;

	// FF_FIX takes its light from the model sector outright, which is the one case where the plane
	// light list is not the answer.
	if (fl.modelLight)
	{
		lightlevel = gl_ClampLight(rover->model->rc.lightlevel);
		cm = zx::gamecopy::XFloorColormap(rover);
		cm.fogDensity = real->rc.FogDensity;   // [Doruk-Aksoy] a 3D floor's colormap keeps the fog density of the sector it is in, as UZDoom's
	}

	BakeOnePlane(sub, pr.model, pr.isceiling, ceiling, lightlevel, cm, alpha, style, false, false, NULL, SectorLightRef(), rover);
}

// [Doruk-Aksoy] Which faces of sec's 3D floors are drawn, read at its middle.
static void SectorSlabFaces(const sector_t *sec, TArray<SlabFaces> &out)
{
	static TArray<SlabPlanes> slabs;
	const TArray<F3DFloor *> &ff = sec->e->rcXFloor.ffloors;
	out.Resize(ff.Size());
	slabs.Resize(ff.Size());
	if (ff.Size() == 0) return;
	const fixed_t x = sec->soundorg[0], y = sec->soundorg[1];
	for (unsigned k = 0; k < ff.Size(); k++)
	{
		const F3DFloor *rover = ff[k];
		SlabPlanes &s = slabs[k];
		s.top = rover->top.plane->ZatPoint(x, y).Raw();
		s.bottom = rover->bottom.plane->ZatPoint(x, y).Raw();
		s.draws = (rover->flags & (FF_EXISTS | FF_RENDERPLANES | FF_THISINSIDE)) == (FF_EXISTS | FF_RENDERPLANES);
		s.invert = (rover->flags & FF_INVERTPLANES) != 0;
		s.both = (rover->flags & FF_BOTHPLANES) != 0;
		s.fix = (rover->flags & FF_FIX) != 0;
		s.translucent = rover->alpha < 255;
		s.topCopied = rover->top.copied;
		s.bottomCopied = rover->bottom.copied;
	}
	ComputeSlabFaces(sec->rc.floorplane.ZatPoint(x, y).Raw(), sec->rc.ceilingplane.ZatPoint(x, y).Raw(), &slabs[0], (int)ff.Size(), &out[0]);
}

// [Doruk-Aksoy] Collapse sub's flat of one slab plane, for one a move has hidden, unless it is the sector's own floor or ceiling, as a flooding or gap-filling slab's can be.
static void SquashSlabFace(const subsector_t *sub, const sector_t *real, const F3DFloor::planeref &pr, bool ceiling)
{
	if (pr.model == real && (pr.isceiling == sector_t::ceiling) == ceiling) return;
	const unsigned at = (unsigned)(sub - subsectors);
	if (at >= g_flatHead.Size()) return;
	for (int i = g_flatHead[at]; i >= 0; i = g_flats[i].next)
		if (g_flats[i].ceiling == ceiling && g_flats[i].model == pr.model && g_flats[i].whichPlane == pr.isceiling && g_flats[i].stamped)
			{ MeshSquash(g_flats[i].range); g_flats[i].stamped = false; }
}

// [Doruk-Aksoy] One face of a slab baked when it draws, else collapsed unless `shared`, another drawn face being the same flat; how many it baked.
static int PutSlabFace(subsector_t *sub, sector_t *real, F3DFloor *rover, bool top, bool ceiling, bool draws, bool shared)
{
	if (draws) Bake3DFace(sub, real, rover, top, ceiling);
	else if (!shared) SquashSlabFace(sub, real, top ? rover->top : rover->bottom, ceiling);
	return draws ? 1 : 0;
}

// [rc4l] A sector's own floor or ceiling as ProcessSector lights it, laid over sub: the sector's own subsector, or with fake another one GL's missing-texture fill covers with it.
static int BakeSectorPlane(subsector_t *sub, sector_t *real, bool ceiling, bool fake)
{
	const int which = ceiling ? sector_t::ceiling : sector_t::floor;
	// [rc4l] A height transfer draws its control sector's planes, and under or over them that sector's textures, light and colour.
	sector_t transfer;
	sector_t *src = fake ? real : zx::fakeflat::TransferSector(real, &transfer, false);
	int ll = gl_ClampLight(ceiling ? src->rc.GetCeilingLight() : src->rc.GetFloorLight());
	FColormap cm;
	cm.FromSector(src->rc);
	// [Doruk-Aksoy] An EE plane or horizon portal is a portal plane too, as UZDoom's ValidatePortal finds one, so it takes the plane's own alpha.
	const bool portal = src->portals[which] != NULL ||
		zx::gamecopy::PlaneHorizonOf(src, which).kind != zx::portaltable::PortalHorizonKind::kNone;
	const float alpha = ComputePlaneAlpha(portal, FIXED2FLOAT(src->rc.GetAlpha(which)), src->rc.GetReflect(which));
	// [rc4l] GL reflects a plane with no portal stack on it, and a fully reflective one still needs the surface the reflection is painted on.
	const bool reflects = src->rc.GetReflect(which) > 0 && !portal;
	if (real->e != NULL && real->e->rcXFloor.ffloors.Size() != 0)
	{
		lightlist_t *light = zx::gamecopy::GetPlaneLight(real, ceiling ? real->rc.ceilingplane : real->rc.floorplane, ceiling);
		if (ComputePlaneTakesBandLight(ceiling, (real->rc.GetFlags(which) & PLANEF_ABSLIGHTING) != 0, light->fromsector,
				light->p_lightlevel == &real->rc.lightlevel))
			ll = *light->p_lightlevel;
		cm.CopyLightColor(light->extra_colormap);
	}
	if (alpha == 0.0f && !reflects) return 0;
	// [rc4l] Lit from the table only when nothing but the sector's own plane lights it: no height transfer, no 3D floor's light list, no missing-texture fill.
	SectorLightRef lightFrom;
	if (!fake && src == real && (real->e == NULL || real->e->rcXFloor.ffloors.Size() == 0))
	{
		lightFrom.sector = (int)(real - sectors);
		lightFrom.kind = ceiling ? kSectorLitCeiling : kSectorLitFloor;
	}
	BakeOnePlane(sub, real, which, ceiling, ll, cm, alpha, STYLE_Translucent, reflects, fake, src, lightFrom);
	return 1;
}

void RefreshTransferArea()
{
	if (sectors == NULL || numsectors <= 0 || subsectors == NULL) return;
	// [rc4l] The render sector, as SetViewArea takes it.
	sector_t *vs = R_PointInSubsector(viewx, viewy)->render_sector;
	sector_t *hs = vs != NULL ? vs->heightsec : NULL;
	const bool has = hs != NULL && !(hs->rc.MoreFlags & SECF_IGNOREHEIGHTSEC);
	const int area = ComputeViewArea(has, FIXED2FLOAT(viewz), has ? FIXED2FLOAT(hs->rc.floorplane.ZatPoint(viewx, viewy)) : 0.f,
		has ? FIXED2FLOAT(hs->rc.ceilingplane.ZatPoint(viewx, viewy)) : 0.f, has && (hs->rc.MoreFlags & SECF_FAKEFLOORONLY) != 0);
	if (!zx::fakeflat::SetTransferArea(area)) return;
	for (int i = 0; i < numsectors; i++)
		if (zx::fakeflat::ViewDependent(&sectors[i])) BakeFlatsForSector(i);
	RebakeTransferSegs();
}

static int BakeFlatsForSubsector(subsector_t *sub)
{
	int made = 0;
	{
		if (sub == NULL || sub->sector == NULL || sub->numlines < 3) return 0;
		// [rc4l] The render sector's own record, as DoSubsector and ProcessSector take it: the nodebuilder's sector is wrong inside a self-referencing trick, and a fake floor's stand-in lasts one frame.
		sector_t *real = &sectors[ComputeFlatSector(sub->render_sector != NULL ? sub->render_sector->sectornum : -1,
			sub->sector->sectornum)];
		if (real->e == NULL) return 0;
		extsector_t::xfloorcopy &x = real->e->rcXFloor;

		// [rc4l] The sector's own floor and ceiling.
		made += BakeSectorPlane(sub, real, false, false);
		made += BakeSectorPlane(sub, real, true, false);

		// [rc4l] ...and another sector's plane wherever GL's missing-texture fill draws one over this subsector.
		int fakes = 0;
		const FakePlane *fp = FakePlanesFor(int(sub - subsectors), fakes);
		for (int i = 0; i < fakes; i++) made += BakeSectorPlane(sub, &sectors[fp[i].model], fp[i].upper, true);

		// ---- every face of every 3D floor in it ----
		//
		// The four cases are ProcessSector's, which runs two loops -- one for the faces seen from
		// below and one for those seen from above -- and each loop has an ordinary arm and an
		// inverted one.
		// [Doruk-Aksoy] Its overlap trim needs no viewer, and says which of the four draw (slabfaces_compute).
		static TArray<SlabFaces> faces;
		SectorSlabFaces(real, faces);
		for (unsigned k = 0; k < x.ffloors.Size(); k++)
		{
			F3DFloor *rover = x.ffloors[k];
			if ((rover->flags & (FF_EXISTS | FF_RENDERPLANES | FF_THISINSIDE))
				!= (FF_EXISTS | FF_RENDERPLANES)) continue;
			// A fog face draws no texture at all -- GLFlat::Process nulls the material for it -- so
			// there is nothing for the mesh to hold.
			if (rover->flags & FF_FOG) continue;

			// [Doruk-Aksoy] A thin slab's planes are one, so a face hidden for one of them is still the other's.
			const SlabFaces &f = faces[k];
			const bool thin = rover->top.model == rover->bottom.model && rover->top.isceiling == rover->bottom.isceiling;
			made += PutSlabFace(sub, real, rover, true, false, f.topUp, thin && f.bottomUp);        // [rc4l] walkable top, seen from above
			made += PutSlabFace(sub, real, rover, false, true, f.bottomDown, thin && f.topDown);    // [rc4l] underside, seen from below
			made += PutSlabFace(sub, real, rover, true, true, f.topDown, thin && f.bottomDown);     // [rc4l] the top, seen from below
			made += PutSlabFace(sub, real, rover, false, false, f.bottomUp, thin && f.topUp);       // [rc4l] the bottom, seen from above
		}
	}
	return made;
}

// [rc4l] Collapse a subsector's fake planes, so a fill that has moved away stops drawing; the ones still there are baked again over them.
static void SquashFakeFlats(int sub)
{
	if (sub < 0 || (unsigned)sub >= g_flatHead.Size()) return;
	for (int i = g_flatHead[sub]; i >= 0; i = g_flats[i].next)
		if (g_flats[i].fake && g_flats[i].range.count > 0) { MeshSquash(g_flats[i].range); g_flats[i].stamped = false; }
}

int BakeFlatsFromMap()
{
	if (subsectors == NULL || numsubsectors <= 0 || sectors == NULL) return 0;
	TArray<int> changed;
	RecomputeAllFakePlanes(changed);
	for (unsigned i = 0; i < changed.Size(); i++) SquashFakeFlats(changed[i]);
	int made = 0;
	for (int i = 0; i < numsubsectors; i++) made += BakeFlatsForSubsector(&subsectors[i]);
	return made;
}

// [rc4l] The fills' changed subsectors drop their old fake planes and bake again.
static void RebakeChangedFills(const TArray<int> &changed)
{
	for (unsigned i = 0; i < changed.Size(); i++)
	{
		SquashFakeFlats(changed[i]);
		BakeFlatsForSubsector(&subsectors[changed[i]]);
	}
}

void RefreshFakePlanes(const TArray<int> &movedSectors, const TArray<int> &changedSides)
{
	TArray<int> changed;
	RecomputeFakePlanesFor(changed, movedSectors, changedSides);
	RebakeChangedFills(changed);
}

// [Doruk-Aksoy] A plane as the flats that went along take it: where its texture lies now, or no use for one that slopes, shows another sector's planes or has a 3D floor that is gone.
struct MovedPlane
{
	bool ok = false;
	const void *material = NULL;
	long long xoffs = 0, yoffs = 0, xscale = 0, yscale = 0;
	angle_t angle = 0;
	PlaneUVAffine uv = {};
};

static MovedPlane MovedPlaneOf(const FlatKey &k, const sector_t *real)
{
	MovedPlane p;
	sector_t *const model = const_cast<sector_t *>(k.model);
	if (model == NULL || zx::fakeflat::ViewDependent(model)) return p;
	GLSectorPlane plane;
	plane.GetFromCopy(model, k.whichPlane);
	if (k.rover != NULL)
	{
		const TArray<F3DFloor *> &ff = real->e->rcXFloor.ffloors;
		unsigned i = 0;
		while (i < ff.Size() && ff[i] != k.rover) i++;
		if (i == ff.Size()) return p;
		leveledit::PlaceOnFloor(*k.rover, model, plane.xoffs, plane.yoffs, plane.angle);
	}
	p.material = plane.texture == skyflatnum ? NULL : zx::materials::MaterialForTextureId(plane.texture);
	if (p.material == NULL || (plane.plane.a | plane.plane.b) != 0) return p;
	PlaneUVTransform t;
	zx::surfaces::PlaneUVFor(plane, p.material, t);
	p.uv = ComputePlaneUVAffine(t);
	p.xoffs = plane.xoffs.Raw(); p.yoffs = plane.yoffs.Raw();
	p.xscale = plane.xscale.Raw(); p.yscale = plane.yscale.Raw();
	p.angle = plane.angle;
	p.ok = true;
	return p;
}

struct MovedPlaneKey
{
	const sector_t *model;
	const F3DFloor *rover;
	int whichPlane;
	bool operator==(const MovedPlaneKey &k) const { return model == k.model && rover == k.rover && whichPlane == k.whichPlane; }
};
struct MovedPlaneHash
{
	size_t operator()(const MovedPlaneKey &k) const { return (((size_t)k.model >> 4) * 31 + ((size_t)k.rover >> 4)) * 2 + (size_t)k.whichPlane; }
};
typedef std::unordered_map<MovedPlaneKey, MovedPlane, MovedPlaneHash> MovedPlanes;

// [Doruk-Aksoy] A flat to put where its subsector went.
struct FlatMove { int flat, sub; const MovedPlane *plane; };

// [Doruk-Aksoy] A subsector's flats added to those PlaceFlats puts where it went; false, with none added, when one needs a bake.
static bool MoveFlats(int subIndex, MovedPlanes &planes, std::vector<FlatMove> &moves)
{
	const subsector_t &sub = subsectors[subIndex];
	if ((unsigned)subIndex >= g_flatHead.Size()) return false;
	const sector_t *const real = sub.render_sector != NULL ? sub.render_sector : sub.sector;
	const int n = (int)sub.numlines;
	if (n < 3 || n > kMaxFanVertices || real->e == NULL) return false;
	const size_t first = moves.size();
	for (int i = g_flatHead[subIndex]; i >= 0; i = g_flats[i].next)
	{
		const FlatKey &k = g_flats[i];
		if (!k.stamped) continue;
		const auto found = planes.emplace(MovedPlaneKey{ k.model, k.rover, k.whichPlane }, MovedPlane());
		if (found.second) found.first->second = MovedPlaneOf(k, real);
		const MovedPlane &p = found.first->second;
		if (!p.ok || k.fan != n || k.scrolled || k.stamp.material != p.material || k.stamp.xscale != p.xscale || k.stamp.yscale != p.yscale)
		{
			moves.resize(first);
			return false;
		}
		moves.push_back({ i, subIndex, &p });
	}
	for (size_t i = first; i < moves.size(); i++)
	{
		FlatKey &k = g_flats[moves[i].flat];
		k.stamp.xoffs = moves[i].plane->xoffs;
		k.stamp.yoffs = moves[i].plane->yoffs;
		k.stamp.angle = moves[i].plane->angle;
		MeshMoveRange(k.range);
	}
	return true;
}

// [Doruk-Aksoy] The corners of the flats that moved and what of their textures lies there, on every idle lane since no two share a vertex.
static void PlaceFlats(const std::vector<FlatMove> &moves)
{
	auto place = [&moves](int lo, int hi, int)
	{
		for (int i = lo; i < hi; i++)
		{
			const FlatKey &k = g_flats[moves[i].flat];
			const PlaneUVAffine &uv = moves[i].plane->uv;
			const subsector_t &sub = subsectors[moves[i].sub];
			const int n = (int)sub.numlines, used = ComputeFanTriangleVertexCount(n);
			MeshVertex corners[kMaxFanVertices];
			MeshVertex *const out = MeshRangeVertices(k.range);
			for (int c = 0; c < n; c++)
			{
				const vertex_t &v = *sub.firstline[c].v1;
				corners[c].Set(v.fx, out[0].z, v.fy, uv.u0 + uv.ux * v.fx + uv.uy * v.fy, uv.v0 + uv.vx * v.fx + uv.vy * v.fy);
			}
			ComputeFanTriangles(corners, n, ComputeFlatWindingReversed(k.ceiling), out);
			for (unsigned v = (unsigned)used; v < k.range.count; v++) out[v] = out[used - 1];
		}
	};
	zx::jobs::ParallelChunksHere((int)moves.size(), 64, place);
	ZX_COUNT("mesh/flats_moved", "flats", (double)moves.size());
}

bool SectorFlatsFresh(int sector)
{
	const sector_t &s = sectors[sector];
	int fakes = 0;
	FakeSubsModelledOn(sector, fakes);
	if (fakes > 0 || (s.e != NULL && s.e->XFloor.attached.Size() > 0)) return false;
	for (int i = 0; i < s.subsectorcount; i++)
	{
		const size_t sub = (size_t)(s.subsectors[i] - subsectors);
		if (sub >= g_flatSweep.size() || g_flatSweep[sub] != g_flatSweeps) return false;
	}
	return true;
}

void PatchFlats(const leveledit::LevelPatch &patch)
{
	PatchFakePlanes(patch);
	g_movedFlats.insert(g_movedFlats.end(), patch.carried.begin(), patch.carried.end());
	for (int sub : patch.subsectors)
	{
		if ((unsigned)sub >= g_flatHead.Size()) continue;
		for (int i = g_flatHead[sub], next; i >= 0; i = next)
		{
			next = g_flats[i].next;
			g_flats[i].next = -1;
			g_flats[i].stamped = false;
			g_looseFlats.push_back(i);
		}
		g_flatHead[sub] = -1;
	}
	g_owedFlats.insert(g_owedFlats.end(), patch.subsectors.begin(), patch.subsectors.end());
}

void BakePatchedFlats()
{
	{ ZX_ZONE("mesh/patched_fills"); TArray<int> none; RefreshFakePlanes(none, none); }
	ZX_ZONE("mesh/patched_flats");
	std::sort(g_owedFlats.begin(), g_owedFlats.end());
	g_owedFlats.erase(std::unique(g_owedFlats.begin(), g_owedFlats.end()), g_owedFlats.end());
	g_flatSweep.resize((size_t)numsubsectors, 0);
	g_flatSweeps++;
	for (int sub : g_owedFlats) { BakeFlatsForSubsector(&subsectors[sub]); g_flatSweep[(size_t)sub] = g_flatSweeps; }
	g_owedFlats.clear();
	MovedPlanes planes;
	static std::vector<FlatMove> moves;
	moves.clear();
	for (int sub : g_movedFlats)
	{
		if (g_flatSweep[(size_t)sub] == g_flatSweeps) continue;
		g_flatSweep[(size_t)sub] = g_flatSweeps;
		if (MoveFlats(sub, planes, moves)) continue;
		for (int i = (unsigned)sub < g_flatHead.Size() ? g_flatHead[sub] : -1; i >= 0; i = g_flats[i].next) if (!g_flats[i].fake) g_flats[i].stamped = false;
		SquashFakeFlats(sub);
		BakeFlatsForSubsector(&subsectors[sub]);
	}
	g_movedFlats.clear();
	PlaceFlats(moves);
	// [Doruk-Aksoy] What no flat took draws nothing, and the oldest past the few kept give their ranges back.
	const size_t extra = g_looseFlats.size() > kLooseFlats ? g_looseFlats.size() - kLooseFlats : 0;
	for (size_t i = 0; i < g_looseFlats.size(); i++)
	{
		FlatKey &k = g_flats[g_looseFlats[i]];
		if (i >= extra) { if (MeshFindPiece(k.range.offset) != NULL && MeshFindPiece(k.range.offset)->range.count > 0) MeshSquash(k.range); continue; }
		MeshRetireRange(k.range);
		ComputeFreeLift(g_lifts, k.liftSlot);
		k.range.count = 0;
		k.liftSlot = -1;
		g_emptyFlats.push_back(g_looseFlats[i]);
	}
	g_looseFlats.erase(g_looseFlats.begin(), g_looseFlats.begin() + extra);
}

void RefreshAllFakePlanes()
{
	TArray<int> changed;
	RecomputeAllFakePlanes(changed);
	RebakeChangedFills(changed);
}

void RebakeFakesModelledOn(int sector)
{
	int count = 0;
	const int *subs = FakeSubsModelledOn(sector, count);
	for (int i = 0; i < count; i++) BakeFlatsForSubsector(&subsectors[subs[i]]);
}

// [rc4l] One sector's planes again, because it moved.
//
// Nothing re-asks the flat cache each frame, so a lift's floor would keep the height it was baked at
// while the player rides it; InvalidateMovedSectors re-bakes walls from the map for the same reason.
int BakeFlatsForSector(int sectorIndex)
{
	if (sectors == NULL || sectorIndex < 0 || sectorIndex >= numsectors) return 0;
	sector_t &sec = sectors[sectorIndex];
	int made = 0;
	for (int i = 0; i < sec.subsectorcount; i++) made += BakeFlatsForSubsector(sec.subsectors[i]);
	return made;
}


// ---------------------------------------------------------------------------
// Sprites
// ---------------------------------------------------------------------------

// [rc4l] Sprites go into the DYNAMIC stream, rebuilt every frame -- see staticmesh.h. They are
// billboards built for one viewpoint, so they are not level geometry and must never be baked.
// [rc4l] Particles among them, for fua_particles.
static int g_particlesThisFrame = 0;
static int g_skyQuadsCaptured = 0;
static TArray<int> g_skyWalks;   // [rc4l] Walks per list, so a second walk per frame shows up as a count.
static SkyViewpointVotes g_skyVotes = { 0 };   // [Doruk-Aksoy] the skyboxes the visible sky surfaces name and how much sky each showed
// [rc4l] The player's view was walked outside GL this frame (features/visibility), and its slot holds what that walk reached.
static bool g_mainVisibility = false;
static bool g_cameraVisibility = false;   // [Doruk-Aksoy] a camera texture's walk marked kCameraWalkSlot, since the player's last
// [rc4l] The portal views (stacked views, skybox walks, line mirrors) came from a visibility walk since GL last walked.
static bool g_portalViewsDerived = false;
// [rc4l] Per walk slot, GL's walks filled it since a visibility walk last did, so all of it must be cleared.
static TArray<bool> g_slotNeedsClear;
// [rc4l] Per walk slot, the ids a visibility walk marked last, so the next clears just those.
static TArray<TArray<int> > g_slotMarked;
// [rc4l] One list per view the backend draws, indexed by the kSkyCapture* lists, and the one the walk in progress fills.
// [Doruk-Aksoy] Each with the walls of the EE plane and horizon portals the walk saw, which features/horizon paints, so both empty together.
struct SkyCapture
{
	TArray<MeshVertex> quads;
	TArray<SkyHorizonWall> horizons;
	void Clear() { quads.Clear(); horizons.Clear(); }
};
static TArray<SkyCapture> g_skyLists;
static int g_skyList = kSkyCaptureNone;
// [Doruk-Aksoy] Which part of the mirrors' and skyboxes' lists each view's walk filled this frame.
static std::vector<SkyViewRange> g_skyViewRanges;
// [rc4l] The player's walk's sky holes this frame, kSkyHoleFloats each, for the scene shader.
static TArray<float> g_skyHoles;

int SkyQuadsCaptured() { return g_skyQuadsCaptured; }

// [rc4l] A walk starting: an outer one empties the list it fills, and a portal re-entry (mirror, skybox) fills none.
namespace { bool s_mainView = true; int s_sceneNesting = 0; }
void SetMainView(bool mainView) { s_mainView = mainView; }
bool MainView() { return s_mainView; }
void EnterScene() { s_sceneNesting++; }
void LeaveScene() { if (s_sceneNesting > 0) s_sceneNesting--; }

// [rc4l] The stacked views the player's walk saw this frame, by slot, and the portal whose view GL is walking now.
static TArray<StackViewKey> g_stackPortals;
static TArray<StackViewInfo> g_stackInfo;
static TArray<TArray<MeshVertex> > g_stackVerts;
static int g_stackUsed = 0;
static int s_stackWalk = -1;
static TArray<unsigned int> g_stackVis;
// [rc4l] The views the level can show at once and the walk slots each id has with them, set at level load.
static int g_stackCapacity = 0;
// [Doruk-Aksoy] The portals that was made for, and the mirrors' share of the views with how many of it this frame's reflections took (ComputeStackSlotsOpen).
static int g_stackPortalCount = 0, g_stackMirrorViews = 0, g_stackMirrorUsed = 0;
static int g_walkSlots = kFirstStackWalkSlot;

static void SetStackViewCapacity(int portals, int mirrors)
{
	g_stackCapacity = ComputeStackViewCapacity(portals, mirrors);
	g_stackPortalCount = portals;
	g_stackMirrorViews = ComputeStackMirrorViews(portals, mirrors);
	g_stackMirrorUsed = 0;
	g_walkSlots = ComputeWalkSlots(g_stackCapacity);
	g_stackPortals.Resize(g_stackCapacity);
	g_stackInfo.Resize(g_stackCapacity);
	g_stackVerts.Resize(g_stackCapacity);
	for (int i = 0; i < g_stackCapacity; i++)
	{
		g_stackPortals[i] = StackViewKey();
		g_stackInfo[i] = StackViewInfo();
		g_stackVerts[i].Clear();
	}
	const int lists = ComputeSkyCaptureLists(g_stackCapacity);
	g_skyLists.Resize(lists);
	g_skyWalks.Resize(lists);
	for (int i = 0; i < lists; i++) { g_skyLists[i].Clear(); g_skyWalks[i] = 0; }
	g_slotNeedsClear.Resize(g_walkSlots);
	g_slotMarked.Resize(g_walkSlots);
	for (int s = 0; s < g_walkSlots; s++) { g_slotNeedsClear[s] = true; g_slotMarked[s].Clear(); }
	g_stackUsed = 0;
	g_stackVis.Clear();
}
// [rc4l] A level with no stacked views until the first load says otherwise.
static const bool s_capacitySet = (SetStackViewCapacity(0, 0), true);

void SizeStackViews()
{
	// [Doruk-Aksoy] Line portals too, whatever each shows now, since one can be given a destination later.
	int views = 0;
	for (int i = 0; i < numlines; i++) if ((lines[i].special == Line_Mirror && lines[i].sidedef[1] == NULL) || lines[i].portalindex != UINT_MAX) views++;
	SetStackViewCapacity(StackPortalsInUse(), views);
}

int StackViewCapacity() { return g_stackCapacity; }
int StackViewPortals() { return g_stackPortalCount; }
int WalkSlots() { return g_walkSlots; }

// [rc4l] Whether a sky list is one this level has.
static bool HasSkyList(int list) { return list >= 0 && list < (int)g_skyLists.Size(); }

// [Doruk-Aksoy] What the last frame's mirrors and skyboxes saw of the sky, let go.
static void ForgetSharedSkies()
{
	g_skyLists[kSkyCaptureMirror].Clear();
	g_skyLists[kSkyCaptureSkybox].Clear();
	g_skyViewRanges.clear();
}

StackWalk::StackWalk(int slot) : saved(s_stackWalk) { s_stackWalk = slot; }

static bool s_skyboxWalk = false;
static bool g_skyboxWalked = false;
SkyboxWalk::SkyboxWalk() : saved(s_skyboxWalk) { s_skyboxWalk = true; }
SkyboxWalk::~SkyboxWalk() { s_skyboxWalk = saved; }
bool SkyboxWalked() { return g_skyboxWalked; }

static int s_skyboxCapture = -1;
SkyboxCapture::SkyboxCapture(int record) : saved(s_skyboxCapture) { s_skyboxCapture = record; }
SkyboxCapture::~SkyboxCapture() { s_skyboxCapture = saved; }
int SkyboxCaptureView() { return s_skyboxCapture; }

// [rc4l] The line mirrors the walk in progress looks through, outermost first, and the id of the view they make.
static TArray<int> s_mirrorPath;
static int s_mirrorView = -1;
// [rc4l] This frame's mirror views past the first reflection, by their paths.
static std::vector<std::vector<int> > g_mirrorPaths;
// [rc4l] The line mirrors GL's walk went through since the player's walk began this frame.
// [Doruk-Aksoy] Only those the player's own view shows, as a mirror seen inside a reflection alone is drawn there (MirrorViewOf) and not again as the player's.
static TArray<int> g_walkedMirrors;
static bool s_mirrorIsMirror = false;
MirrorWalk::MirrorWalk(int line, bool mirror) : savedView(s_mirrorView), savedMirror(s_mirrorIsMirror)
{
	s_mirrorIsMirror = mirror;
	s_mirrorPath.Push(line);
	// [rc4l] Named once here, on the walk's own thread, so the lanes deriving its sprites only read it.
	const int depth = (int)s_mirrorPath.Size();
	s_mirrorView = ComputeMirrorViewId(depth, line, depth > 1 ? ComputeAddMirrorPath(g_mirrorPaths, &s_mirrorPath[0], depth) : -1, numlines);
}

// [Doruk-Aksoy] The player's own skybox is no mirror's view, its actors going by its record (SkyboxCapture).
SkyboxStep::SkyboxStep(int record) : savedView(s_mirrorView)
{
	s_mirrorPath.Push(ComputeSkyboxStep(record));
	const int depth = (int)s_mirrorPath.Size();
	s_mirrorView = depth > 1 ? ComputeMirrorViewId(depth, s_mirrorPath[0], ComputeAddMirrorPath(g_mirrorPaths, &s_mirrorPath[0], depth), numlines) : -1;
}
SkyboxStep::~SkyboxStep()
{
	s_mirrorView = savedView;
	s_mirrorPath.Resize(s_mirrorPath.Size() - 1);
}
int PortalViewName() { return s_mirrorPath.Size() == 0 ? -1 : s_mirrorView >= 0 ? s_mirrorView : s_mirrorPath[0]; }
int SkyVerticesHeld(int list) { return HasSkyList(list) ? (int)g_skyLists[list].quads.Size() : 0; }
void NameViewSky(int list, int first)
{
	const SkyViewRange r = { PortalViewName(), list, first, SkyVerticesHeld(list) - first };
	g_skyViewRanges.push_back(r);
}
const MeshVertex *ViewSkyVertices(int &count, int view)
{
	const int at = ComputeSkyViewRange(g_skyViewRanges, view);
	if (at < 0) return SkyQuadVertices(count, kSkyCaptureMain);
	const SkyViewRange &r = g_skyViewRanges[at];
	count = r.count;
	return count > 0 ? &g_skyLists[r.list].quads[r.first] : NULL;
}

int SkyboxesUnder(const int *path, int depth, int *out, int max)
{
	return ComputeSkyboxesUnder(g_mirrorPaths, path, depth, out, max);
}

int MirrorViewOf(const int *path, int depth)
{
	return ComputeMirrorViewOf(g_mirrorPaths, path, depth, numlines);
}
void MirrorSteps(std::vector<int> &out)
{
	ComputeMirrorSteps(g_mirrorPaths, numlines, out);
}
void AddWalkedMirror(int line)
{
	if (!MirrorWalkedThisFrame(line)) g_walkedMirrors.Push(line);
}
bool MirrorWalkedThisFrame(int line)
{
	for (unsigned i = 0; i < g_walkedMirrors.Size(); i++) if (g_walkedMirrors[i] == line) return true;
	return false;
}
bool MirrorWalkIsMirror() { return s_mirrorIsMirror; }

// [Doruk-Aksoy] Each as its view and sector in one key, a view once walked never adding to another's.
static std::unordered_set<unsigned long long> g_viewReflectors;
static unsigned long long ViewReflectorKey(int view, int sector) { return (unsigned long long)(unsigned)view << 32 | (unsigned)sector; }
void AddViewReflector(int sector) { g_viewReflectors.insert(ViewReflectorKey(s_mirrorView, sector)); }
bool ViewReachesReflector(int view, int sector) { return g_viewReflectors.count(ViewReflectorKey(view, sector)) != 0; }
MirrorWalk::~MirrorWalk()
{
	s_mirrorIsMirror = savedMirror;
	s_mirrorView = savedView;
	s_mirrorPath.Resize(s_mirrorPath.Size() - 1);
}

// [rc4l] The light GLWall::RenderMirrorSurface draws each line mirror's sheen in, from the first walk to reach it this frame.
static TArray<MirrorSheenShade> g_mirrorSheens;
const MeshPiece *MirrorSheen(int line)
{
	for (unsigned i = 0; i < g_mirrorSheens.Size(); i++) if (g_mirrorSheens[i].line == line) return &g_mirrorSheens[i].shade;
	return NULL;
}
void AddMirrorSheen(int line, int lightlevel, const FColormap &cm)
{
	if (MirrorSheen(line) != NULL) return;
	MirrorSheenShade s;
	s.line = line;
	// [rc4l] gl_SetColor and gl_SetFog as RenderMirrorSurface calls them: no relative light, and fogged to black as an added surface.
	CaptureShading(lightlevel, 0, cm, s.shade, false, true);
	g_mirrorSheens.Push(s);
}
StackWalk::~StackWalk() { s_stackWalk = saved; }

static int StackWalkSlot() { return s_stackWalk < g_stackUsed ? s_stackWalk : -1; }

// [Doruk-Aksoy] In a mirror or skybox too, each step of whose path is a scene of its own.
int StackCaptureSlot() { return ComputeOutsideSkyboxCapture(s_skyboxCapture, ComputeStackCaptureSlot(s_mainView, s_sceneNesting - (int)s_mirrorPath.Size(), StackWalkSlot())); }

// [rc4l] Marks an id for the walk in progress: a skybox's, a stacked view's, or the player's own, which a sky hole lets through what it drew.
static void NoteWalked(int id)
{
	if (g_stackVis.Size() == 0) return;
	const int slot = ComputeWalkSlot(s_skyboxWalk, s_stackWalk >= 0, StackCaptureSlot(), PlayerWalkActive());
	if (slot < 0 || id < 0 || id >= numsubsectors + numsides) return;
	ComputeMarkStackVisible(&g_stackVis[0], id, slot, g_walkSlots);
	if (slot == kSkyboxWalkSlot) g_skyboxWalked = true;
}
void NoteWalkedSubsector(int subsector) { if (subsector < numsubsectors) NoteWalked(subsector); }
void NoteWalkedSide(int side) { if (side >= 0 && side < numsides) NoteWalked(numsubsectors + side); }

const unsigned int *StackVisibility(int &words)
{
	words = ComputeWalkBitsNeeded(g_stackUsed, (int)g_skyHoles.Size(), g_skyboxWalked, g_mainVisibility, g_cameraVisibility) ? (int)g_stackVis.Size() : 0;
	return words ? &g_stackVis[0] : NULL;
}

const float *SkyHoles(int &count)
{
	count = (int)g_skyHoles.Size() / kSkyHoleFloats;
	return count ? &g_skyHoles[0] : NULL;
}

int PieceStackId(const MeshPiece &p)
{
	if (p.linkId >= 0) return p.linkId;
	int count = 0;
	const MeshVertex *v = MeshVertexData(count);
	float cx, cy, cz;
	if (numsubsectors <= 0 || !ComputeCentroid(v, (unsigned)count, p.range.offset, p.range.count, cx, cy, cz)) return -1;
	float px, py;
	const bool wall = ComputePieceProbe(cx, cy, p.normX, p.normY, p.normZ, px, py);
	const subsector_t *ss = R_PointInSubsector(FLOAT2FIXED(px), FLOAT2FIXED(py));
	if (ss == NULL) return -1;
	if (!wall) return int(ss - subsectors);
	// [rc4l] A wall belongs to the side of the seg it lies on, the one of its subsector's segs nearest its centre.
	int best = -1;
	float bestD = 1e30f;
	for (DWORD i = 0; i < ss->numlines; i++)
	{
		const seg_t &sg = ss->firstline[i];
		if (sg.sidedef == NULL) continue;
		const float d = ComputeSegmentDistance2(cx, cy, FIXED2FLOAT(sg.v1->x), FIXED2FLOAT(sg.v1->y),
			FIXED2FLOAT(sg.v2->x), FIXED2FLOAT(sg.v2->y));
		if (d < bestD) { bestD = d; best = int(sg.sidedef - sides); }
	}
	return (best >= 0) ? numsubsectors + best : int(ss - subsectors);
}

int StackViewCount() { return g_stackUsed; }
StackViewInfo StackView(int slot) { return g_stackInfo[slot]; }
const MeshVertex *StackViewVertices(int slot, int &count)
{
	count = (int)g_stackVerts[slot].Size();
	return count ? &g_stackVerts[slot][0] : NULL;
}

// [rc4l] The slot of a portal's stacked view, made on its first surface of the frame, or -1 once every slot is taken.
// [Doruk-Aksoy] Seen through `parent`, its eye moved by that view's move as well.
static int StackSlotFor(const FPortal *portal, int parent)
{
	const int before = g_stackUsed, view = PortalViewName();
	const StackViewKey key = { portal, view, parent };
	const int open = ComputeStackSlotsOpen(view, g_stackMirrorUsed, g_stackMirrorViews, g_stackUsed, g_stackCapacity);
	const int slot = zx::hwrender::ComputeSlotFor<StackViewKey>(g_stackCapacity > 0 ? &g_stackPortals[0] : NULL, g_stackUsed, open, key);
	if (slot >= 0 && slot == before)
	{
		if (view >= 0) g_stackMirrorUsed++;
		StackViewInfo &v = g_stackInfo[slot];
		const StackViewInfo outer = parent >= 0 ? g_stackInfo[parent] : StackViewInfo();
		v.dx = outer.dx + FIXED2FLOAT(portal->xDisplacement);
		v.dy = outer.dy + FIXED2FLOAT(portal->yDisplacement);
		v.ceiling = portal->plane == sector_t::ceiling;
		v.view = view;
		v.parent = parent;
		v.depth = parent >= 0 ? outer.depth + 1 : 1;
	}
	return slot;
}

int AddStackWall(const FPortal *portal, int parent, float x1, float y1, float x2, float y2, const float *zb, const float *zt)
{
	const int slot = StackSlotFor(portal, parent);
	if (slot < 0) return slot;
	MeshVertex q[6];
	MakeWallQuad(q, x1, y1, x2, y2, zb, zt);
	for (int k = 0; k < 6; k++) g_stackVerts[slot].Push(q[k]);
	return slot;
}


// [rc4l] The last walks begun, newest last: which view, how deep, and what the list they emptied held.
struct SkyWalkNote { bool mainView; int nesting; int list; int heldBefore; };
static SkyWalkNote g_walkNotes[8];
static int g_walkNoteCount = 0;

// [rc4l] What the last frame's walks left: the skybox they named, the sky holes, the stacked views and the mirrors they reached.
static void ForgetFrameWalks()
{
	g_mainVisibility = false;
	g_cameraVisibility = false;
	g_portalViewsDerived = false;
	for (int s = 0; s < g_walkSlots; s++) g_slotNeedsClear[s] = true;
	ComputeClearSkyVotes(g_skyVotes);
	g_skyHoles.Clear();
	g_skyboxWalked = false;
	g_stackUsed = g_stackMirrorUsed = 0;
	g_walkedMirrors.Clear();
	g_mirrorSheens.Clear();
	for (int i = 0; i < g_stackCapacity; i++) { g_stackVerts[i].Clear(); g_skyLists[kSkyCaptureStack + i].Clear(); }
	ForgetSharedSkies();
	g_mirrorPaths.clear();
	g_viewReflectors.clear();
	g_stackVis.Resize((unsigned)ComputeStackVisWords(numsubsectors + numsides, g_walkSlots));
	if (g_stackVis.Size() > 0) memset(&g_stackVis[0], 0, g_stackVis.Size() * sizeof(unsigned int));
}

int BeginSkyWalk()
{
	g_skyList = ComputeSkyCaptureList(s_mainView, s_sceneNesting, StackWalkSlot(), s_mirrorPath.Size() > 0);
	if (!HasSkyList(g_skyList)) g_skyList = kSkyCaptureNone;
	const SkyWalkNote note = { s_mainView, s_sceneNesting, g_skyList,
		g_skyList == kSkyCaptureNone ? -1 : (int)g_skyLists[g_skyList].quads.Size() / 6 };
	g_walkNotes[g_walkNoteCount++ % 8] = note;
	if (g_skyList == kSkyCaptureNone) return g_skyList;
	// [rc4l] Every mirror walk of the frame adds to the mirrors' list, which the player's walk empties.
	if (g_skyList != kSkyCaptureMirror) g_skyLists[g_skyList].Clear();
	// [rc4l] The player's walk starts the frame, so last frame's stacked views and their skies go with it.
	if (g_skyList == kSkyCaptureMain) ForgetFrameWalks();
	g_skyWalks[g_skyList]++;
	return g_skyList;
}

void BeginSlotVisibility(int slot)
{
	// [rc4l] Only this slot: what GL's walks captured in the others before standalone (the mirrors' sheens) is all standalone has of them.
	const int ids = numsubsectors + numsides;
	const unsigned words = (unsigned)ComputeStackVisWords(ids, g_walkSlots);
	if (g_stackVis.Size() != words)
	{
		g_stackVis.Resize(words);
		if (words > 0) memset(&g_stackVis[0], 0, words * sizeof(unsigned int));
		for (int s = 0; s < g_walkSlots; s++) { g_slotNeedsClear[s] = false; g_slotMarked[s].Clear(); }
	}
	TArray<int> &marked = g_slotMarked[slot];
	if (g_slotNeedsClear[slot])
	{
		for (int id = 0; id < ids; id++) ComputeClearStackVisible(&g_stackVis[0], id, slot, g_walkSlots);
		g_slotNeedsClear[slot] = false;
	}
	else
		for (unsigned i = 0; i < marked.Size(); i++) ComputeClearStackVisible(&g_stackVis[0], marked[i], slot, g_walkSlots);
	marked.Clear();
}

void NoteSlotVisible(int slot, int id)
{
	if (g_stackVis.Size() == 0 || id < 0 || id >= numsubsectors + numsides) return;
	ComputeMarkStackVisible(&g_stackVis[0], id, slot, g_walkSlots);
	g_slotMarked[slot].Push(id);
	if (slot == kSkyboxWalkSlot) g_skyboxWalked = true;
}

void MarkSlotBits(int slot, const int *ids, int count)
{
	if (g_stackVis.Size() == 0) return;
	for (int i = 0; i < count; i++)
		if (ids[i] >= 0 && ids[i] < numsubsectors + numsides) ComputeMarkStackVisible(&g_stackVis[0], ids[i], slot, g_walkSlots);
}

void NoteSlotMarked(int slot, const int *ids, int count)
{
	if (g_stackVis.Size() == 0 || count <= 0) return;
	TArray<int> &marked = g_slotMarked[slot];
	for (int i = 0; i < count; i++) marked.Push(ids[i]);
	if (slot == kSkyboxWalkSlot) g_skyboxWalked = true;
}

void SetMainVisibility(bool on) { g_mainVisibility = on; }
bool MainVisibility() { return g_mainVisibility; }
void SetCameraVisibility(bool on) { g_cameraVisibility = on; }
bool CameraVisibility() { return g_cameraVisibility; }

void BeginPortalViews()
{
	g_stackUsed = g_stackMirrorUsed = 0;
	for (int i = 0; i < g_stackCapacity; i++)
	{
		g_stackVerts[i].Clear();
		g_skyLists[kSkyCaptureStack + i].Clear();
		BeginSlotVisibility(ComputeStackWalkSlot(i));
	}
	BeginSlotVisibility(kSkyboxWalkSlot);
	ForgetSharedSkies();
	g_mirrorPaths.clear();
	g_viewReflectors.clear();
	g_skyboxWalked = false;
	g_walkedMirrors.Clear();
	g_mirrorSheens.Clear();
	g_portalViewsDerived = true;
}

bool PortalViewsDerived() { return g_portalViewsDerived; }

void ForgetWalks()
{
	for (unsigned i = 0; i < g_skyLists.Size(); i++) g_skyLists[i].Clear();
	ForgetFrameWalks();
}
int SkyWalks(int list) { return HasSkyList(list) ? g_skyWalks[list] : 0; }
void PrintSkyWalkNotes()
{
	for (int i = g_walkNoteCount > 8 ? g_walkNoteCount - 8 : 0; i < g_walkNoteCount; i++)
	{
		const SkyWalkNote &n = g_walkNotes[i % 8];
		Printf("  walk %d: %s view, nesting %d, list %d, emptied %d quads\n", i, n.mainView ? "main" : "camera", n.nesting, n.list, n.heldBefore);
	}
	for (int i = 0; i < g_skyVotes.count; i++)
	{
		const zx::gamecopy::ActorRecord *r = zx::gamecopy::Record(g_skyVotes.viewpoint[i]);
		Printf("  skybox vote: record %d at %.0f,%.0f, tier %d, %.0f units of sky wall\n", g_skyVotes.viewpoint[i],
			r != NULL ? FIXED2FLOAT(r->x) : 0.f, r != NULL ? FIXED2FLOAT(r->y) : 0.f, g_skyVotes.tier[i], g_skyVotes.length[i]);
	}
}

// [Doruk-Aksoy] How many sky walls each mirror and skybox view saw, and with `walls` where each stands.
static void PrintViewSkies(bool walls)
{
	for (size_t i = 0; i < g_skyViewRanges.size(); i++)
	{
		const SkyViewRange &r = g_skyViewRanges[i];
		Printf("  %s view %d: sky holds %d\n", r.list == kSkyCaptureMirror ? "mirror" : "skybox", r.view, r.count / 6);
		for (int q = 0; walls && q < r.count; q += 6)
		{
			const MeshVertex *v = &g_skyLists[r.list].quads[r.first + q];
			Printf("    %.0f,%.0f to %.0f,%.0f from %.0f to %.0f\n", v[0].x, v[0].y, v[2].x, v[2].y, v[0].z, v[2].z);
		}
	}
}

// [rc4l] The record of the viewpoint the visible sky surfaces name; -1 until a walk has produced one.
int SkyQuadViewpoint() { return ComputeSkyViewpointWinner(g_skyVotes); }
int SkyQuadViewpoints(int *out, int max) { return ComputeSkyViewpointRanking(g_skyVotes, out, max); }

const MeshVertex *SkyQuadVertices(int &count, int list)
{
	count = HasSkyList(list) ? (int)g_skyLists[list].quads.Size() : 0;
	return count ? &g_skyLists[list].quads[0] : NULL;
}

// [rc4l] Models are cleared with sprites because they arrive with them, and a stale count reads as a model still there.
void CountParticle() { g_particlesThisFrame++; }
void ClearSprites() { g_particlesThisFrame = 0; ModelStatsReset(); }

// [rc4l] The sweep's own arithmetic, kept from the last frame that ran one.
static int g_swSeen = 0, g_swNoSector = 0, g_swBehind = 0, g_swOffScreen = 0, g_swProcessed = 0;
void RecordSpriteSweep(int seen, int noSector, int behind, int offScreen, int processed)
{
	g_swSeen = seen; g_swNoSector = noSector; g_swBehind = behind;
	g_swOffScreen = offScreen; g_swProcessed = processed;
}

static int g_cameraInView = 0, g_cameraProcessed = 0;
void RecordCameraSweep(int inView, int processed) { g_cameraInView = inView; g_cameraProcessed = processed; }

// [rc4l] How many particles the backend was handed for the last frame, which standalone takes from the visibility walk.
DIAG_ONLY_CCMD( fua_particles )
{
	Printf( "particles: %d drawn this frame\n", zx::levelmesh::g_particlesThisFrame );
}

DIAG_ONLY_CCMD( fua_sprite_sweep )
{
	if (g_swSeen == 0) { Printf( "fua_sprite_sweep: no sweep has run yet.\n" ); return; }
	const int culled = g_swNoSector + g_swBehind + g_swOffScreen;
	Printf( "fua_sprite_sweep: %d actors iterated, %d culled (%d no sector, %d behind, %d off screen),\n",
		g_swSeen, culled, g_swNoSector, g_swBehind, g_swOffScreen );
	Printf( "  %d derived, %d sprite pieces in the dynamic stream\n", g_swProcessed, SpritePieceCount() );
	if (g_cameraInView > 0) Printf( "  last camera texture: %d actors in its cone, %d derived\n", g_cameraInView, g_cameraProcessed );
}

int SpritePieceCount()
{
	int count = 0, quads = 0;
	const MeshPiece *pieces = DynPieces(count);
	for (int i = 0; i < count; i++) if (pieces[i].quad) quads++;
	return quads;
}

// [rc4l] One quad of the wall between heights zb and zt at its two ends into a view's sky list, a list of its own because GL's skybox re-entry clears the dynamic stream with DynClear.
static void PushSkyQuad(int list, float x1, float y1, float x2, float y2, const float *zb, const float *zt, int skyKey, int viewpoint)
{
	if (zt[0] <= zb[0] && zt[1] <= zb[1]) return;
	MeshVertex q[6];
	MakeWallQuad(q, x1, y1, x2, y2, zb, zt);
	// [rc4l] Which sky it shows rides in u, which a sky surface is never textured by (ComputeSkyQuadKey).
	// [Doruk-Aksoy] And the skybox it names in v (-1 for none), so each sky surface samples its own skybox's picture.
	for (int k = 0; k < 6; k++) { q[k].u = (float)skyKey; q[k].v = (float)viewpoint; g_skyLists[list].quads.Push(q[k]); }
	g_skyQuadsCaptured++;
}

// [rc4l] A sky quad, as GEOMETRY, taken from GL as it emits it.
//
// GL paints its sky through a stencil built from these, so anything further away than one is
// behind the sky and the depth buffer says so. This backend painted the sky full-screen before
// the world instead, which is the same picture only while nothing is drawn BEYOND a sky surface
// -- and the map-derived bake, having no visibility test, draws walls GL culls.
//
// Taken from GL rather than derived, and that is the point: GL emits these only for segs its BSP
// walk reaches, so the set carries GL VISIBILITY with it. Deriving them from the map was tried
// three ways and every one over-emitted -- on the reported vantage GL produces sky quads for FOUR
// linedefs where the map has thousands of sky segs. See docs/skybleed-scope.md.
void AddViewSkyQuad(int list, float x1, float y1, float x2, float y2, const float *zb, const float *zt, int viewpoint, int skyKey)
{
	if (!fua_mesh_sky || !HasSkyList(list)) return;
	VoteSkyViewpoint(list, x1, y1, x2, y2, viewpoint);
	PushSkyQuad(list, x1, y1, x2, y2, zb, zt, skyKey, viewpoint);
}

void VoteSkyViewpoint(int list, float x1, float y1, float x2, float y2, int viewpoint)
{
	if (!fua_mesh_sky || !HasSkyList(list)) return;
	ComputeSkyViewpointVote(g_skyVotes, list, viewpoint, std::sqrt((x2 - x1) * (x2 - x1) + (y2 - y1) * (y2 - y1)));
}

int WalkSkyList() { return g_skyList; }

void AddViewSkyHorizon(int list, const SkyHorizonWall &w)
{
	if (!fua_mesh_sky || !HasSkyList(list)) return;
	g_skyLists[list].horizons.Push(w);
}

const SkyHorizonWall *SkyHorizonWalls(int &count, int list)
{
	count = HasSkyList(list) ? (int)g_skyLists[list].horizons.Size() : 0;
	return count ? &g_skyLists[list].horizons[0] : NULL;
}

void AddViewSkyHole(int list, float x1, float y1, float x2, float y2, const float *zfloor, const float *zceil)
{
	if (!fua_mesh_sky || !HasSkyList(list)) return;
	// [rc4l] The player's own go to the scene shader, which drops only what GL's walk did not draw behind them; another view's, or one past the shader's room, still paints sky over everything behind it.
	if (ComputeSkyHoleToShader(list, (int)g_skyHoles.Size() / kSkyHoleFloats))
	{
		float rec[kSkyHoleFloats];
		ComputeSkyHoleRecord(x1, y1, x2, y2, zfloor, zceil, rec);
		for (int i = 0; i < kSkyHoleFloats; i++) g_skyHoles.Push(rec[i]);
		return;
	}
	PushSkyQuad(list, x1, y1, x2, y2, zfloor, zceil, 0, -1);
}


void BeginViewSky(int list)
{
	if (!HasSkyList(list)) return;
	g_skyLists[list].Clear();
	if (list != kSkyCaptureMain) return;
	ComputeClearSkyVotes(g_skyVotes);
	g_skyHoles.Clear();
}

void MakeWallQuad(MeshVertex *out6, float x1, float y1, float x2, float y2,
	const float *zbottom2, const float *ztop2)
{
	MeshVertex fan[4];
	fan[0].Set(x1, zbottom2[0], y1, 0.f, 0.f);
	fan[1].Set(x1, ztop2[0],    y1, 0.f, 0.f);
	fan[2].Set(x2, ztop2[1],    y2, 0.f, 0.f);
	fan[3].Set(x2, zbottom2[1], y2, 0.f, 0.f);
	int w = 0;
	for (int t = 0; t < 2; t++)
		for (int c = 0; c < 3; c++)
			out6[w++] = fan[ComputeFanTriangleVertex(4, t, c)];
}

bool PlayerWalkActive()
{
	return ComputeOwnsFrameCapture(s_mainView, s_sceneNesting);
}

int MirrorCaptureView() { return ComputeOutsideSkyboxCapture(s_skyboxCapture, ComputeMirrorCaptures((int)s_mirrorPath.Size(), s_mainView, s_sceneNesting) ? s_mirrorView : -1); }

static bool s_cameraCapture = false;
CameraCapture::CameraCapture(bool on) : saved(s_cameraCapture) { s_cameraCapture = on; }
CameraCapture::~CameraCapture() { s_cameraCapture = saved; }

bool DynamicCaptureActive() { return ComputeCapturesDynamic(PlayerWalkActive(), s_cameraCapture, StackCaptureSlot(), MirrorCaptureView(), s_skyboxCapture); }


void RegisterDecal(const MeshVertex *quad, const void *material, int translation,
                   int blendMode, float alpha,
                   int lightlevel, int rel, const FColormap &colormap,
                   bool redToAlpha, unsigned int alphaColor,
                   float sortX, float sortY, float sortZ, const float *dynLight, int onMirror)
{
	if (!DynamicCaptureActive()) return;   // [rc4l] only a walk the backend draws again
	if (quad == NULL || material == NULL) return;

	// GL draws the decal as a 4-vertex TRIANGLE FAN, so the triangles are (0,1,2) and (0,2,3) --
	// not the strip order the sprite path uses, which would fold the quad in half.
	MeshVertex tris[6];
	tris[0] = quad[0]; tris[1] = quad[1]; tris[2] = quad[2];
	tris[3] = quad[0]; tris[4] = quad[2]; tris[5] = quad[3];
	const int count = 6;

	MeshPiece mp;
	mp.range.offset = 0;
	mp.range.count = 0;
	mp.material = material;
	mp.mirrorView = MirrorCaptureView();
	mp.stackSlot = StackCaptureSlot();
	mp.skyView = s_skyboxCapture;
	mp.onMirror = onMirror;
	// [rc4l] A decal takes its dynamic light from the CPU, and its NORMAL is what says so.
	//
	// gl_SetDynSpriteLight computes the light for this decal and RegisterDecal folds it into the
	// vertex colour below, exactly as for a sprite. The shader must therefore not add the lights a
	// second time, and what tells it not to is a zero normal -- MeshPiece's default, deliberately
	// left alone here rather than filled in from the wall the decal is stuck to.
	//
	// That is an easy thing to undo by accident, so it is written down: giving a decal a real normal
	// would look like an improvement and would silently restore the double count. Measured on an
	// unshaded decal (PlasmaScorch, the only kind that can show it) under a blue torch, the blue a
	// dynamic light added was GL +12.4 against the backend's +19.7 -- 59% too much -- and +14.3
	// once the lights were left to the CPU.
	mp.dynLightIndex = -1;
	mp.lightLevel = lightlevel;
	mp.lightColor = colormap.LightColor.d;
	mp.fadeColor = colormap.FadeColor.d;
	CaptureRunShading(lightlevel, rel, colormap, mp);

	mp.translation = translation;
	mp.alpha = alpha;
	mp.blendMode = blendMode;
	// [rc4l] Coplanar with the wall it is glued to, so it needs the depth bias GL gets from
	// glPolygonOffset. See MeshPiece::depthBias.
	mp.depthBias = true;
	// [rc4l] A shaded decal's texture is an alpha mask and its colour is its own AlphaColor, so the
	// colour is folded into the vertex light here and the shader shades a white texel. GL does the
	// same thing with SetObjectColor plus TM_REDTOALPHA.
	// [rc4l] The dynamic light the SHADER would have added, folded in BEFORE the decal's own colour.
	//
	// gl_SetDynSpriteLight hands a decal's dynamic light to GL as a uniform, so a capture that takes
	// the vertex colour alone arrives unlit -- the same hole the HUD weapon had, where a muzzle flash
	// lit the room and left the weapon dark.
	//
	// Before, not after, because that is where GL puts it. main.fp computes
	// (texel * uObjectColor) * (vertexLight + dynLight): the decal's own colour multiplies the whole
	// lit result, dynamic light included. Adding it afterwards instead makes the decal colour scale
	// only the sector light, and a SCORCH MARK is the case that exposes the difference -- its colour
	// is black, so the multiply gives zero and the added light is then the entire fragment. Every
	// burn mark in the room lit up in the colour of whatever light reached it. Multiplied instead,
	// black stays black however bright the room gets, which is what GL draws.
	if (dynLight != NULL)
	{
		mp.colorR = (mp.colorR + dynLight[0] > 1.f) ? 1.f : mp.colorR + dynLight[0];
		mp.colorG = (mp.colorG + dynLight[1] > 1.f) ? 1.f : mp.colorG + dynLight[1];
		mp.colorB = (mp.colorB + dynLight[2] > 1.f) ? 1.f : mp.colorB + dynLight[2];
	}

	mp.redToAlpha = redToAlpha;
	if (redToAlpha)
	{
		float r, g, b;
		ComputeUnpackRGB(alphaColor, r, g, b);
		mp.colorR *= r; mp.colorG *= g; mp.colorB *= b;
		// [rc4l] An alpha-mask decal ALWAYS blends: its coverage lives in the texture's red channel,
		// so there is no such thing as an opaque one. Classified by alpha alone an unfaded decal
		// comes out as blend mode 0, takes the opaque pipeline, and is sampled as a colour image --
		// which paints a bright blob where GL paints a dark burn. Only the faded ones looked right,
		// so it read as "decals glow" rather than "the wrong shader".
		if (mp.blendMode == 0) mp.blendMode = 1;
	}
	// [rc4l] An ADDITIVE decal is not fogged, because GL does not fog one either.
	//
	// GLWall::DrawDecal forces the fog colour to black for the duration of an additive draw and puts
	// it back afterwards. Additive blending only ever brightens, so fogging one toward the sector's
	// fade colour tints light that should simply get weaker with distance: in a fogged room a BFG's
	// glow came out carrying the fog's colour in Vulkan and clean in GL.
	if (blendMode == 2) mp.fadeColor = 0;

	mp.sortX = sortX; mp.sortY = sortY; mp.sortZ = sortZ;

	DynAppend(tris, count, mp);
	g_decalsThisFrame++;
}

}} // namespace zx::levelmesh

// [rc4l] What each sky list holds now, and the walks that filled them since the last ask: two main walks a frame is the fault that hid wdiexsec's sky.
DIAG_ONLY_CCMD(fua_sky_quads)
{
	static int lastMain = 0, lastCamera = 0;
	int heldMain = 0, heldCamera = 0;
	zx::levelmesh::SkyQuadVertices(heldMain, zx::levelmesh::kSkyCaptureMain);
	zx::levelmesh::SkyQuadVertices(heldCamera, zx::levelmesh::kSkyCaptureCamera);
	const int walksMain = zx::levelmesh::SkyWalks(zx::levelmesh::kSkyCaptureMain);
	const int walksCamera = zx::levelmesh::SkyWalks(zx::levelmesh::kSkyCaptureCamera);
	Printf("sky quads captured since load: %d (fua_mesh_sky is %s)\n", zx::levelmesh::SkyQuadsCaptured(),
		fua_mesh_sky ? "on" : "off");
	Printf("  player's view holds %d after %d walks; camera textures hold %d after %d walks\n",
		heldMain / 6, walksMain - lastMain, heldCamera / 6, walksCamera - lastCamera);
	for (int i = 0; i < zx::levelmesh::StackViewCount(); i++)
	{
		int heldStack = 0, wallVerts = 0;
		zx::levelmesh::SkyQuadVertices(heldStack, zx::levelmesh::kSkyCaptureStack + i);
		zx::levelmesh::StackViewVertices(i, wallVerts);
		const zx::levelmesh::StackViewInfo v = zx::levelmesh::StackView(i);
		Printf("  stacked view %d: %s, moved %.0f,%.0f, %d stack walls, sky holds %d, in view %d\n", i,
			v.ceiling ? "ceiling" : "floor", v.dx, v.dy, wallVerts / 6, heldStack / 6, v.view);
	}
	zx::levelmesh::PrintViewSkies(argv.argc() > 1);
	lastMain = walksMain;
	lastCamera = walksCamera;
	zx::levelmesh::PrintSkyWalkNotes();
}
