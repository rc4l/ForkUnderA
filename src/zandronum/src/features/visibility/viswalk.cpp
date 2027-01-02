// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/visibility/viswalk.h"
#include <cstdint>
#include <cstddef>
#include "features/gamecopy/decals.h"   // [rc4l] which sides carry decals
#include "features/jobs/computation/laneonce_compute.h"
#include "features/gamecopy/polyobjs.h"   // [rc4l] the polyobject BSPs the fill copied
#include "features/gamecopy/seen.h"   // [rc4l] the seen bits the walk marks
#include "features/gamecopy/level.h"   // [rc4l] the level as the render copy holds it
#include "features/gamecopy/actors.h"   // [rc4l] the actor records a portal view hands out
#include "features/gamecopy/computation/elementindex_compute.h"   // [Doruk-Aksoy] ComputeIndexIn, a vertex's index by address
#include "features/modelreach/modelreach.h"   // [Doruk-Aksoy] the wide actors a portal view's walk left out

#include "features/visibility/computation/clipranges_compute.h"
#include "features/visibility/computation/closedline_compute.h"
#include "features/visibility/computation/coverage_compute.h"
#include "features/hwrender/computation/skylook_compute.h"   // [rc4l] ComputeSkyQuadKey, which sky a sky wall shows
#include "features/visibility/computation/mirrorview_compute.h"
#include "features/hwrender/computation/linemirror_compute.h"   // [rc4l] ComputeLineViewDrawn, how deep mirrors and line portals recurse
#include "features/visibility/computation/walkslices_compute.h"
#include "features/jobs/jobs.h"   // [rc4l] the pool a sliced walk runs on
#include "features/jobs/computation/sharedarray_compute.h"   // [rc4l] the marks a walk's lanes share
#include "features/jobs/computation/orderedmarks_compute.h"   // [Doruk-Aksoy] the ranks several slices reached, in order
#include "features/horizon/horizon.h"   // [rc4l] OwnsSky
#include "features/levelmesh/wallcache.h"   // [rc4l] the backend's walk bits and sky surfaces
#include "features/levelmesh/flatmesh.h"    // [rc4l] the stacked views, and the scene nesting a stacked view's sprites are captured in
#include "features/levelmesh/staticmesh.h"
#include "features/levelmesh/fakeplanes.h"   // [rc4l] FakePlanesFor, a fill's model sector
#include "features/levelmesh/computation/flatmesh_compute.h"   // [rc4l] the walk slots, the sky lists and a sky hole's size
#include "features/surfaces/surfacebuild.h"   // [Doruk-Aksoy] IsPortalWindow, a line portal's wall
#include "features/surfaces/computation/skywall_compute.h"
#include "features/surfaces/computation/wallgeom_compute.h"   // [rc4l] where a pinched wall ends, as SetWallCoordinates moves it
#include "features/materials/materials.h"     // [rc4l] whether a one-sided wall has a texture, as GL asks
#include "features/viewsetup/spriteview.h"   // [rc4l] the sprite view inside a portal view
#include "features/visibility/skyfog.h"
#include "features/hwrender/computation/skyfog_compute.h"
#include "features/viewsetup/viewsetup.h"    // [rc4l] the view's actor and frustum
#include "features/fixed64/computation/angle_interp_compute.h"   // [rc4l] a skybox's turn, as GL interpolates it
#include "g_shared/a_sharedglobal.h"        // [rc4l] ASkyViewpoint
#include "p_lnspec.h"                       // [rc4l] Line_Horizon
#include "r_defs.h"                         // [rc4l] secplane_t, which p_3dfloors.h uses without including
#include "p_3dfloors.h"                     // [rc4l] F3DFloor, a 3D floor's control sector
#include "c_console.h"                      // [rc4l] C_ShouldForceInterpolation
#include "p_local.h"                        // [rc4l] P_PointOnLineSide, a mirror's clip
#include "features/gamecopy/particles.h"   // [rc4l] which subsectors have particles to hand over
#include "po_man.h"                         // [rc4l] polyobjects, whose BSPs a sliced walk builds first

#include "r_defs.h"
#include "r_state.h"
#include "r_sky.h"
#include "r_utility.h"
#include "textures/textures.h"
#include "c_cvars.h"
#include "c_dispatch.h"
#include "stats.h"   // [rc4l] cycle_t, to time the player's walks

// [rc4l] GL's fake flats, view area and portal coverage, which decide what a height transfer hides and where a stacked view starts, until they are ported (P5).
#include "features/fakeflat/fakeflat.h"   // [rc4l] gl_FakeFlat
#include "features/stackportals/stackportals.h"   // [rc4l] FPortal, portals, gl_BuildPortalCoverage
#include "features/rendersettings/rendersettings.h"   // [rc4l] the render settings it reads
#include "features/portals/computation/portals_compute.h"   // [Doruk-Aksoy] ComputeWallShowsPortal, a wall copying a sector portal
#include "features/portals/computation/portaleye_compute.h"   // [Doruk-Aksoy] ComputePortalEye, a line portal's eye

#include <string.h>
#include <algorithm>
#include <atomic>
#include <memory>
#include <unordered_map>
#include <vector>
#include "features/telemetry/telemetry.h"

// [rc4l] Slices the player's walk is split into by view angle and run on the job pool: -1 is one a lane, 1 walks it on the main thread alone.
CVAR(Int, fua_vis_slices, -1, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)
// [rc4l] Move the player's walk's slice edges walk to walk so each slice has about the same work.
CVAR(Bool, fua_vis_balance, true, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)
// [Doruk-Aksoy] Slice the walks of camera textures, stacks, skyboxes, mirrors and line portals too, once one is big enough to be worth it.
CVAR(Bool, fua_vis_viewslices, true, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)
EXTERN_CVAR(Bool, r_noskyboxes)
EXTERN_CVAR(Bool, r_mirrors)
EXTERN_CVAR(Bool, r_mirror_envmap)
EXTERN_CVAR(Int, r_mirror_recursions)
EXTERN_CVAR(Int, r_portal_recursions)

namespace zx { namespace visibility {

namespace {

// [rc4l] A portal a walk looked into, in the order GL makes its GLPortal: a stacked view, a skybox or a line mirror, the lines GL's portal keeps (x1, y1, x2, y2, raw), a stacked view's slot, and the subsectors its coverage starts from.
struct PortalView
{
	FPortal *stack;
	int skybox;   // [rc4l] the skybox's record, -1 for none
	line_t *mirror;
	line_t *lineportal;   // [Doruk-Aksoy] a visual line portal's origin line, or NULL
	int slot;
	std::vector<long long> lines;
	std::vector<subsector_t *> subs;
};

// [rc4l] What the walk in progress is for.
struct WalkSpec
{
	int slot;                         // [rc4l] the walk-bit slot it marks, or -1
	int skyList;                      // [rc4l] the kSkyCapture* list its sky surfaces fill
	bool player;                      // [rc4l] the player's own walk: stacked walls, and the flats pass that gives stacked views their subsectors
	int viewRecord;                   // [rc4l] the record of who GL's mViewActor is, whose own skybox is not entered, -1 for none
	std::vector<PortalView> *portals; // [rc4l] where the skyboxes (and for the player the stacked views) it looks into go, or NULL
	const unsigned char *covered;     // [rc4l] a stacked view's covered subsectors, unclipped on reaching them, or NULL
	const unsigned char *nodeCovered; // [rc4l] and the nodes over them, entered whatever the clipper says
	line_t *mirror;                   // [rc4l] a line mirror's walk, which leaves out what lies behind the mirror, or NULL; [Doruk-Aksoy] a line portal's names its destination line
	void (*particles)(subsector_t *sub, sector_t *sector);   // [rc4l] where each subsector reached goes for its particles, or NULL
	const PortalView *stack;          // [Doruk-Aksoy] a stacked view's walk that looks for the stacks it shows, or NULL
	int stackDepth;                   // [Doruk-Aksoy] and how many stacked views deep that view is
	bool lineViews;                   // [Doruk-Aksoy] a skybox's or a stacked view's walk that looks for the line mirrors and line portals standing in it
	bool showsStacks = false;         // [Doruk-Aksoy] a mirror's or a skybox's walk that looks for the stacks its picture shows
	bool stackInSkybox = false;       // [Doruk-Aksoy] a stacked view's walk inside a skybox
};

WalkSpec g_spec;

// [Doruk-Aksoy] Whether the walk looks for stacked planes, as the player's does, a mirror's, a skybox's and a stacked view's that can nest another.
bool FindsStacks() { return g_spec.player || g_spec.stack != NULL || g_spec.showsStacks; }

// [Doruk-Aksoy] Whether the walk looks for line mirrors and line portals: the player's, one through either, a skybox's and a stacked view's, whose mirrors GL's portals recurse into.
bool FindsMirrors() { return g_spec.player || g_spec.mirror != NULL || g_spec.lineViews; }

// [Doruk-Aksoy] Whether the walk makes a view of a stack on portal's plane: the player's, a mirror's and a skybox's always, a stacked view's by ComputeStackNests.
bool MakesStackView(const FPortal *portal)
{
	return g_spec.player || g_spec.showsStacks || (g_spec.stack != NULL && zx::levelmesh::ComputeStackNests(g_spec.stack->stack->plane, portal->plane, g_spec.stackDepth));
}
// [rc4l] P_PointOnLineSide against the copy's vertices, which a polyobject moves.
bool BehindLine(fixed_t x, fixed_t y, const line_t *line)
{
	const fixed_t x1 = line->v1->rc.x, y1 = line->v1->rc.y;
	return DMulScale32(y - y1, line->v2->rc.x - x1, x1 - x, line->v2->rc.y - y1) > 0;
}
// [Doruk-Aksoy] A line's two ends from the copy, as the portal rules take them.
zx::portaltable::PortalLineEnds LineEnds(const line_t *line)
{
	const zx::portaltable::PortalLineEnds ends = { FIXED2DBL(line->v1->rc.x), FIXED2DBL(line->v1->rc.y), FIXED2DBL(line->v2->rc.x), FIXED2DBL(line->v2->rc.y) };
	return ends;
}

// [Doruk-Aksoy] Whether this walk goes on through the line portal at seg.
bool WalksThroughWindow(const seg_t *seg) { return FindsMirrors() && zx::surfaces::IsPortalWindow(seg); }

// [rc4l] The skyboxes whose walks are in progress, never entered again from inside, kept here rather than as GL's MF_JUSTHIT on the live actor.
std::vector<int> g_walkingSkyboxes;
bool WalkingSkybox(int record) { return std::find(g_walkingSkyboxes.begin(), g_walkingSkyboxes.end(), record) != g_walkingSkyboxes.end(); }
// [rc4l] The walk makes sky surfaces, stacked walls or portals, so it builds each linedef's walls once.
bool g_deriving = false;
// [rc4l] The clipper a walk starts from, which each of its slices copies.
ClipRanges g_clip;
const int kMaxSlices = 64;
// [rc4l] The player's walk's slice edges as fractions of the open view, and the work each slice did last walk.
std::vector<double> g_sliceNext;
// [Doruk-Aksoy] What one view's walk leaves its next: its slices' edges, the segs it tried and the seg its view area switched at; and, for fua_vis_report, its walks since the last and what they took.
struct ViewSlices
{
	std::vector<double> edges;
	long long tried = 0;
	seg_t *transfer = NULL;
	int walks = 0, slices = 0;
	double ms = 0, slowestMs = 0, sliceMs = 0;
};
ViewSlices g_playerSlices;
// [Doruk-Aksoy] Every other view's, by ComputeViewKey.
std::unordered_map<unsigned long long, ViewSlices> g_viewSlices;
std::vector<long long> g_sliceWork;
// [rc4l] Sectors in the order the walk first reached them, as GL's RenderThings takes them.
std::vector<sector_t *> g_sectorOrder;
long long g_viewx = 0, g_viewy = 0;
// [rc4l] Every walk's subsectors, sidedefs and sectors since the player's last derived walk, stamped with that walk's frame, and the sidedefs and sectors as lists in index order, made when first asked for.
zx::jobs::SharedArray<unsigned> g_subSeen, g_sideSeen, g_sectorSeen;
std::vector<int> g_seenSides, g_seenSectors;
// [Doruk-Aksoy] Those stamped since the lists were last made, noted by each walk as it stamps them, where looking through every stamp of the level took longer than a small walk.
zx::jobs::OrderedMarks g_sideNoted, g_sectorNoted;
// [rc4l] The sidedefs with decals the last walk saw, each once, in index order.
std::vector<int> g_decalSides;
unsigned g_seenFrame = 1;
bool g_seenListsReady = false;
// [rc4l] Linedefs whose walls this walk has built, since GL builds a line's once a walk from its first visible seg.
std::vector<unsigned char> g_lineDone;
const int kNoSkyDraw = 89;   // [rc4l] gl_sky.cpp's NoSkyDraw sector special

// [rc4l] The portals the player's last derived walk looked into, and its eye.
std::vector<PortalView> g_playerPortals;
long long g_playerX = 0, g_playerY = 0;
// [rc4l] The BSP as coverage nodes, built once a level, and a stacked view's covered subsectors and nodes.
std::vector<CoverageNode> g_coverageNodes;
std::vector<unsigned char> g_covered, g_nodeCovered;
std::vector<int> g_coveredList;   // [Doruk-Aksoy] the subsectors g_covered marks, once each, which the node marks climb from
// [rc4l] What the player's walks cost since the last report, the main view's and its portal views' apart, since a frame capped by vsync hides both.
int g_timedWalks = 0;
double g_walkMs = 0, g_walkMaxMs = 0, g_portalWalkMs = 0;
// [rc4l] The clipping half of every walk, sliced or not, and how many slices the player's walks ran in.
double g_clipMs = 0;
long long g_walkSlices = 0;
// [rc4l] And how much they reached: subsectors, segs, segs facing the eye, and segs the clipper let through.
long long g_walkSubs = 0, g_walkSegs = 0, g_walkFacing = 0, g_walkOpen = 0;

bool HasTexture(side_t *side, int part)
{
	FTexture *tex = TexMan(side->rc.GetTexture(part));
	return tex != NULL && tex->UseType != FTexture::TEX_Null;
}

// [rc4l] A sector whose change re-bakes something a walk reached, and the control sectors of the 3D floors in it, which re-bake it with them.
void SeeSector(const sector_t *s, std::vector<int> &seen)
{
	if (s == NULL) return;
	const int i = s->sectornum;
	if (g_sectorSeen.Load(i) == g_seenFrame) return;
	g_sectorSeen.Store(i, g_seenFrame);
	seen.push_back(i);
	const sector_t &real = sectors[i];
	if (real.e == NULL) return;
	for (unsigned k = 0; k < real.e->rcXFloor.ffloors.Size(); k++) SeeSector(real.e->rcXFloor.ffloors[k]->model, seen);
}

// [rc4l] gl_CheckClip's question, with the heights read from the planes as GL reads them.
bool LineCloses(side_t *sidedef, sector_t *front, sector_t *back)
{
	ClosedLineIn in;
	in.stacked = back->StackOf(sector_t::ceiling) != NULL || back->StackOf(sector_t::floor) != NULL ||
		front->StackOf(sector_t::ceiling) != NULL || front->StackOf(sector_t::floor) != NULL;
	if (in.stacked) return false;
	line_t *linedef = sidedef->linedef;
	const secplane_core_t *planes[4] = { &front->rc.floorplane, &front->rc.ceilingplane, &back->rc.floorplane, &back->rc.ceilingplane };
	long long *heights[4] = { in.fsFloor, in.fsCeiling, in.bsFloor, in.bsCeiling };
	for (int p = 0; p < 4; p++)
	{
		const secplane_core_t &plane = *planes[p];
		if (plane.a | plane.b)
		{
			heights[p][0] = plane.ZatPoint(linedef->v1).Raw();
			heights[p][1] = plane.ZatPoint(linedef->v2).Raw();
		}
		else
		{
			const long long h = ComputeFlatPlaneHeight(p == 0 || p == 2, plane.d.Raw());
			heights[p][0] = heights[p][1] = h;
		}
	}
	if (!ComputeLineMayClose(in)) return false;
	in.topTexture = HasTexture(sidedef, side_t::top);
	in.bottomTexture = HasTexture(sidedef, side_t::bottom);
	in.bothCeilingsSky = back->rc.GetTexture(sector_t::ceiling) == skyflatnum && front->rc.GetTexture(sector_t::ceiling) == skyflatnum;
	in.bothFloorsSky = back->rc.GetTexture(sector_t::floor) == skyflatnum && front->rc.GetTexture(sector_t::floor) == skyflatnum;
	return ComputeLineCloses(in);
}

// [rc4l] Whether a sector's height transfer is in force, as gl_FakeFlat and gl_CheckViewArea ask.
bool TransfersHeight(const sector_t *s)
{
	return s->heightsec != NULL && !(s->heightsec->rc.MoreFlags & SECF_IGNOREHEIGHTSEC);
}

// [rc4l] Whether a seg leads from the open into a height transfer in force, the line gl_CheckViewArea decides the view area by.
bool EntersTransfer(const seg_t *seg)
{
	return TransfersHeight(seg->backsector) && !TransfersHeight(seg->frontsector);
}

// [rc4l] The view area such a seg decides: below the water when the front ceiling sits at or under the transfer's floor.
area_t AreaAcross(const seg_t *seg)
{
	const sector_t *front = seg->frontsector, *s = seg->backsector->heightsec;
	return ComputeEyeBelowTransfer(front->rc.ceilingplane.ZatPoint(seg->v1).Raw(), front->rc.ceilingplane.ZatPoint(seg->v2).Raw(),
		s->rc.floorplane.ZatPoint(seg->v1).Raw(), s->rc.floorplane.ZatPoint(seg->v2).Raw()) ? area_below : area_normal;
}

// [rc4l] gl_CheckViewArea on a walk's own view area: the first line from the open into a height transfer decides whether the eye is below its water.
void CheckViewArea(area_t &area, const seg_t *seg)
{
	if (area == area_default && EntersTransfer(seg)) area = AreaAcross(seg);
}

subsector_t *g_sub;
sector_t *g_sector;

// [rc4l] The walk's portal for a stacked plane or a skybox, made the first time it is met, as GetGLPortal and FindPortal make GL's.
PortalView &PortalFor(FPortal *stack, int skybox, line_t *mirror = NULL, line_t *lineportal = NULL)
{
	std::vector<PortalView> &list = *g_spec.portals;
	for (size_t i = 0; i < list.size(); i++)
		if (list[i].stack == stack && list[i].skybox == skybox && list[i].mirror == mirror && list[i].lineportal == lineportal) return list[i];
	PortalView p;
	p.stack = stack;
	p.skybox = skybox;
	p.mirror = mirror;
	p.lineportal = lineportal;
	p.slot = -1;
	list.push_back(p);
	return list.back();
}

// [rc4l] A wall GL adds to its portal's lines, kept as GLPortal::ClearClipper reads them: the glseg back in fixed point.
void AddPortalLine(PortalView &p, float x1, float y1, float x2, float y2)
{
	p.lines.push_back((long long)FLOAT2FIXED(x1));
	p.lines.push_back((long long)FLOAT2FIXED(y1));
	p.lines.push_back((long long)FLOAT2FIXED(x2));
	p.lines.push_back((long long)FLOAT2FIXED(y2));
}

// [rc4l] One thing DeriveSkyWalls makes of a seg, worked out on a lane and applied in walk order: a stacked plane's wall, a sky wall, a sky hole, or a mirror and its sheen.
// [Doruk-Aksoy] Or a wall onto an EE plane or horizon portal.
struct SkyEvent
{
	enum Kind { kStackWall, kSkyWall, kSkyHole, kMirror, kHorizonWall, kLinePortal };
	int kind;
	float x1, y1, x2, y2;
	float zb[2], zt[2];      // [rc4l] a wall's bottom and top, or a hole's floor and ceiling
	FPortal *portal;         // [rc4l] a stacked wall's portal
	int skybox;              // [rc4l] the record of the skybox a sky wall shows, -1 for none
	line_t *mirror;          // [Doruk-Aksoy] or a line portal's origin line
	int special;             // [rc4l] a sky wall's line special
	bool sheen;              // [rc4l] whether a mirror's sheen is drawn, in `light` and `cm`
	int light;
	FColormap cm;
	unsigned fade;           // [rc4l] a sky wall's sector fade colour, which GLWall::SkyPlane gives its sky
	int sky;                 // [rc4l] a sky wall's sector's sky (sector_t::sky), which picks the sky it shows
	zx::gamecopy::PortalHorizon horizon;   // [Doruk-Aksoy] an EE portal wall's portal
	float eyeZ;              // [Doruk-Aksoy] the walk's eye height, which splits an EE portal wall's halves
};

SkyEvent &PushSkyEvent(std::vector<SkyEvent> &out, int kind, float x1, float y1, float x2, float y2, const float *zb, const float *zt)
{
	out.push_back(SkyEvent());
	SkyEvent &e = out.back();
	e.kind = kind;
	e.x1 = x1; e.y1 = y1; e.x2 = x2; e.y2 = y2;
	e.zb[0] = zb[0]; e.zb[1] = zb[1];
	e.zt[0] = zt[0]; e.zt[1] = zt[1];
	return e;
}

// [Doruk-Aksoy] A sky wall in sector's fog and sky showing the copy's skybox record `skybox`, or the plain sky where it can't be drawn.
void PushSkyWall(sector_t *sector, int skybox, float x1, float y1, float x2, float y2, const float *zb, const float *zt, int special, std::vector<SkyEvent> &out)
{
	// [rc4l] Never one being walked already, which GL marks with MF_JUSTHIT on the live actor.
	// [Doruk-Aksoy] And a stacked view inside a skybox, which is drawn before any skybox's picture is there to paint.
	if (r_noskyboxes || skybox < 0 || g_spec.stackInSkybox || g_spec.viewRecord == skybox || WalkingSkybox(skybox)) skybox = -1;
	SkyEvent &e = PushSkyEvent(out, SkyEvent::kSkyWall, x1, y1, x2, y2, zb, zt);
	e.skybox = skybox;
	e.special = special;
	e.fade = sector->rc.ColorMap != NULL ? sector->rc.ColorMap->Fade.d & 0xffffff : 0;
	e.sky = sector->sky;
}

// [Doruk-Aksoy] Whether a plane or slot opens onto an EE plane or horizon portal.
bool IsHorizon(const zx::gamecopy::PortalHorizon &h) { return h.kind != zx::portaltable::PortalHorizonKind::kNone; }

// [Doruk-Aksoy] A wall onto EE portal h, which HWWall::SkyPlane and SkyLine put as a skybox portal and HWEEHorizonPortal draws.
void PushHorizonWall(const zx::gamecopy::PortalHorizon &h, float x1, float y1, float x2, float y2, const float *zb, const float *zt, std::vector<SkyEvent> &out)
{
	SkyEvent &e = PushSkyEvent(out, SkyEvent::kHorizonWall, x1, y1, x2, y2, zb, zt);
	e.horizon = h;
	e.eyeZ = FIXED2FLOAT(viewz);
}

// [rc4l] GLWall::SkyPlane: a stacked plane's wall into its view, a sky's into the walk's sky list with the skybox it names, and either's line into its portal.
void SkyPlane(sector_t *sector, int plane, float x1, float y1, float x2, float y2, const zx::surfaces::SkyWallQuad &q, int special, std::vector<SkyEvent> &out)
{
	FPortal *portal = sector->StackOf(plane);
	if (portal != NULL)
	{
		if (MakesStackView(portal)) PushSkyEvent(out, SkyEvent::kStackWall, x1, y1, x2, y2, q.zbottom, q.ztop).portal = portal;
		return;
	}
	// [Doruk-Aksoy] Before the sky flat, as ValidatePortal finds the portal over whatever texture the plane has.
	const zx::gamecopy::PortalHorizon horizon = zx::gamecopy::PlaneHorizonOf(sector, plane);
	if (IsHorizon(horizon))
	{
		PushHorizonWall(horizon, x1, y1, x2, y2, q.zbottom, q.ztop, out);
		return;
	}
	if (sector->rc.GetTexture(plane) != skyflatnum) return;
	PushSkyWall(sector, zx::gamecopy::SkyBoxOf(sector, plane), x1, y1, x2, y2, q.zbottom, q.ztop, special, out);
}

// [rc4l] The fade of the first sky the player's walk met, whose portal GL makes first and so draws last, leaving its fog on the sky.
bool g_skyFadeSeen = false;
unsigned g_skyFade = 0;

// [rc4l] A sky event into the walk's sky list, portals and mirrors, in the order the walk made it.
void ApplySkyEvent(const SkyEvent &e)
{
	switch (e.kind)
	{
	case SkyEvent::kStackWall:
	{
		PortalView &p = PortalFor(e.portal, -1);
		const int slot = zx::levelmesh::AddStackWall(e.portal, g_spec.stack != NULL ? g_spec.stack->slot : -1, e.x1, e.y1, e.x2, e.y2, e.zb, e.zt);
		if (slot >= 0) p.slot = slot;
		AddPortalLine(p, e.x1, e.y1, e.x2, e.y2);
		break;
	}
	case SkyEvent::kSkyWall:
		if (e.skybox >= 0 && g_spec.portals != NULL) AddPortalLine(PortalFor(NULL, e.skybox), e.x1, e.y1, e.x2, e.y2);
		if (g_spec.player && e.skybox < 0 && !g_skyFadeSeen) { g_skyFadeSeen = true; g_skyFade = e.fade; }
		// [rc4l] A horizon line's sky belongs to features/horizon, which builds it for every eye height.
		if (!zx::horizon::OwnsSky(e.special)) zx::levelmesh::AddViewSkyQuad(g_spec.skyList, e.x1, e.y1, e.x2, e.y2, e.zb, e.zt, e.skybox, zx::hwrender::ComputeSkyQuadKey(e.sky));
		// [Doruk-Aksoy] Its skybox still counts, or a room seen only through horizon lines takes the player's sector's (ZDCMP2's simulation room).
		else zx::levelmesh::VoteSkyViewpoint(g_spec.skyList, e.x1, e.y1, e.x2, e.y2, e.skybox);
		break;
	case SkyEvent::kSkyHole:
		zx::levelmesh::AddViewSkyHole(g_spec.skyList, e.x1, e.y1, e.x2, e.y2, e.zb, e.zt);
		break;
	case SkyEvent::kHorizonWall:
	{
		const zx::levelmesh::SkyHorizonWall w = { e.x1, e.y1, e.x2, e.y2, { e.zb[0], e.zb[1] }, { e.zt[0], e.zt[1] }, e.horizon.origin,
			e.horizon.kind == zx::portaltable::PortalHorizonKind::kFromEye };
		zx::horizon::AddPortalWall(g_spec.skyList, w, zx::hwrender::ComputeSkyQuadKey(sectors[e.horizon.origin].sky), e.eyeZ);
		break;
	}
	case SkyEvent::kLinePortal:
		AddPortalLine(PortalFor(NULL, -1, NULL, e.mirror), e.x1, e.y1, e.x2, e.y2);
		break;
	default:
		AddPortalLine(PortalFor(NULL, -1, e.mirror), e.x1, e.y1, e.x2, e.y2);
		// [Doruk-Aksoy] uzdoom@62afe5f0 hw_walls.cpp PutPortal: in every view that finds one, as a mirror behind the player is seen in another alone.
		if (e.sheen) zx::levelmesh::AddMirrorSheen(int(e.mirror - lines), e.light, e.cm);
		break;
	}
}

// [rc4l] A one-sided Line_Mirror wall the player's walk reached, as GLWall::DoTexture and PutWall take it: its portal, and its sheen in the light of the first piece SplitWall puts.
void NoteMirror(seg_t *seg, sector_t *fs, subsector_t *sub, float x1, float y1, float x2, float y2, const float *zfloor, const float *zceil,
	std::vector<SkyEvent> &out)
{
	// [rc4l] GLWall::Process's light for the wall, before any light band.
	FColormap cm;
	cm.FromSector(fs->rc);
	const int baseLight = gl_ClampLight(fs->rc.lightlevel);
	const bool foggy = !gl_isBlack(cm.FadeColor) || (zx::gamecopy::Level().flags & LEVEL_HASFADETABLE);
	int rel = 0;
	int light = gl_ClampLight(seg->sidedef->GetRcLightLevel(foggy, baseLight, side_t::mid, false, &rel));
	TArray<lightlist_t> &bands = sub->sector->e->rcXFloor.lightlist;
	int band = zx::visibility::kSheenOwnLight;
	if (bands.Size() > 0 && !gl_fixedcolormap)
	{
		zx::surfaces::WallPinch pinch;
		zx::surfaces::ComputeWallPinch(zceil, zfloor, pinch);
		SheenWall w = { x1 + pinch.fracLeft * (x2 - x1), y1 + pinch.fracLeft * (y2 - y1), x1 + pinch.fracRight * (x2 - x1),
			y1 + pinch.fracRight * (y2 - y1), { pinch.ztop[0], pinch.ztop[1] }, { pinch.zbottom[0], pinch.zbottom[1] } };
		std::vector<SheenPlane> planes;
		for (unsigned i = 1; i < bands.Size(); i++)
		{
			const secplane_t &p = bands[i].plane;
			const SheenPlane sp = { double(p.a), double(p.b), double(p.d), double(p.ic), (p.a | p.b) != 0 };
			planes.push_back(sp);
		}
		band = ComputeSheenBand(w, planes.empty() ? NULL : &planes[0], int(bands.Size()));
		if (band == kSheenNothing) return;   // [rc4l] SplitWall put no piece, so GL has no mirror here
	}
	SkyEvent &e = PushSkyEvent(out, SkyEvent::kMirror, x1, y1, x2, y2, zfloor, zceil);
	e.mirror = seg->linedef;
	if (!r_mirror_envmap) return;
	if (gl_fixedcolormap) cm.Clear();
	if (band >= 0)
	{
		// [rc4l] GLWall::Put3DWall's light for the band.
		const lightlist_t &l = bands[band];
		const bool fadewall = l.caster && (l.caster->flags & FF_FADEWALLS) && !gl_isBlack(l.extra_colormap->Fade) && gl_isBlack(cm.FadeColor);
		const bool own = l.p_lightlevel != &seg->sidedef->sector->rc.lightlevel;   // [rc4l] the copied band points at the copy's level
		light = ComputeSheenBandLight(light, own, own ? gl_ClampLight(*l.p_lightlevel) : light, fadewall);
		cm.CopyLightColor(l.extra_colormap);
	}
	e.sheen = true;
	e.light = light;
	e.cm = cm;
}

// [rc4l] The sky and stacked walls GLWall::Process raises from this seg in subsector `sub`, from front sector `fs` and back `bs` as GL's walk hands them over, and a mirror's portal, as events into `out`.
void DeriveSkyWalls(seg_t *seg, sector_t *fs, sector_t *bs, subsector_t *sub, std::vector<SkyEvent> &out)
{
	const int special = seg->linedef->rc.special;
	// [Doruk-Aksoy] A line portal's window comes first, as HWWall::Process puts it before any copy, and with a back sector it is two-sided whatever its line's flags say.
	const bool lineportal = WalksThroughWindow(seg);
	const bool oneSided = special == Line_Horizon || !bs || (!(seg->linedef->rc.flags & (ML_TWOSIDED | ML_3DMIDTEX)) && !lineportal);
	// [rc4l] SkyPlane makes something only of a sky or a stacked plane, so a plane that is neither raises nothing, and with neither, no hole and no mirror the seg is done.
	// [Doruk-Aksoy] An EE plane or horizon portal goes out as a sky does.
	const bool ceilingHorizon = IsHorizon(zx::gamecopy::PlaneHorizonOf(fs, sector_t::ceiling));
	const bool floorHorizon = IsHorizon(zx::gamecopy::PlaneHorizonOf(fs, sector_t::floor));
	const bool ceilingOut = fs->rc.GetTexture(sector_t::ceiling) == skyflatnum || fs->StackOf(sector_t::ceiling) != NULL || ceilingHorizon;
	const bool floorOut = fs->rc.GetTexture(sector_t::floor) == skyflatnum || fs->StackOf(sector_t::floor) != NULL || floorHorizon;
	// [Doruk-Aksoy] A wall copying a sector portal shows it in place of its texture, as HWWall::Process calls SkyLine.
	const unsigned copiedSlot = seg->linedef->rc.portaltransferred;
	const bool copied = !lineportal && zx::portaltable::ComputeWallShowsPortal(oneSided, special, copiedSlot);
	// [rc4l] An untextured one-sided wall is a hole GL's sky fills.
	const bool hole = oneSided && special != Line_Horizon && !copied && !lineportal && !HasTexture(seg->sidedef, side_t::mid);
	const bool mirror = oneSided && special == Line_Mirror && !hole && !copied && FindsMirrors() && r_mirrors;
	if (!ceilingOut && !floorOut && !hole && !mirror && !copied && !lineportal) return;

	vertex_t *v1, *v2;
	if (seg->sidedef->rc.Flags & WALLF_POLYOBJ) { v1 = seg->v1; v2 = seg->v2; }
	else if (seg->sidedef == seg->linedef->sidedef[0]) { v1 = seg->linedef->v1; v2 = seg->linedef->v2; }
	else { v1 = seg->linedef->v2; v2 = seg->linedef->v1; }
	const float x1 = FIXED2FLOAT(v1->rc.x), y1 = FIXED2FLOAT(v1->rc.y), x2 = FIXED2FLOAT(v2->rc.x), y2 = FIXED2FLOAT(v2->rc.y);   // [rc4l] the copy's
	float zfloor[2], zceil[2];
	if (fs->rc.floorplane.a | fs->rc.floorplane.b)
	{
		zfloor[0] = FIXED2FLOAT(fs->rc.floorplane.ZatPoint(v1));
		zfloor[1] = FIXED2FLOAT(fs->rc.floorplane.ZatPoint(v2));
	}
	else zfloor[0] = zfloor[1] = FIXED2FLOAT(-fs->rc.floorplane.d);
	if (fs->rc.ceilingplane.a | fs->rc.ceilingplane.b)
	{
		zceil[0] = FIXED2FLOAT(fs->rc.ceilingplane.ZatPoint(v1));
		zceil[1] = FIXED2FLOAT(fs->rc.ceilingplane.ZatPoint(v2));
	}
	else zceil[0] = zceil[1] = FIXED2FLOAT(fs->rc.ceilingplane.d);

	if (oneSided)
	{
		zx::surfaces::SkyWallQuad q[2];
		zx::surfaces::ComputeSkyNormal(zfloor, zceil, q);
		SkyPlane(fs, sector_t::ceiling, x1, y1, x2, y2, q[0], special, out);
		SkyPlane(fs, sector_t::floor, x1, y1, x2, y2, q[1], special, out);
		if (special == Line_Horizon)
		{
			const int n = zx::surfaces::ComputeHorizonSky(viewz.Raw(), fs->rc.GetPlaneTexZ(sector_t::ceiling).Raw(), fs->rc.GetPlaneTexZ(sector_t::floor).Raw(),
				fs->rc.GetTexture(sector_t::ceiling) == skyflatnum, fs->rc.GetTexture(sector_t::floor) == skyflatnum, q);
			for (int i = 0; i < n; i++) SkyPlane(fs, q[i].ceiling ? sector_t::ceiling : sector_t::floor, x1, y1, x2, y2, q[i], special, out);
		}
		else if (lineportal) PushSkyEvent(out, SkyEvent::kLinePortal, x1, y1, x2, y2, zfloor, zceil).mirror = seg->linedef;
		else if (copied)
		{
			// [Doruk-Aksoy] A copied EE plane or horizon portal shows as HWEEHorizonPortal, the slot being a skybox portal to SkyLine.
			const zx::gamecopy::PortalHorizon horizon = zx::gamecopy::SlotHorizonOf(copiedSlot);
			if (IsHorizon(horizon)) PushHorizonWall(horizon, x1, y1, x2, y2, zfloor, zceil, out);
			else PushSkyWall(fs, zx::gamecopy::WallSkyBoxOf(copiedSlot), x1, y1, x2, y2, zfloor, zceil, special, out);
		}
		else if (hole) PushSkyEvent(out, SkyEvent::kSkyHole, x1, y1, x2, y2, zfloor, zceil);
		else if (mirror) NoteMirror(seg, fs, sub, x1, y1, x2, y2, zfloor, zceil, out);
		return;
	}
	// [rc4l] The back planes at the line's ends, read once for SkyTop and SkyBottom both.
	const fixed_t backCeil1 = bs->rc.ceilingplane.ZatPoint(v1), backCeil2 = bs->rc.ceilingplane.ZatPoint(v2);
	const fixed_t backFloor1 = bs->rc.floorplane.ZatPoint(v1), backFloor2 = bs->rc.floorplane.ZatPoint(v2);
	const bool backOpen = backCeil1 > backFloor1 || backCeil2 > backFloor2;
	// [Doruk-Aksoy] features/udmf-keys: UDMF noskywalls on the back sector or the line leaves the sky walls out too.
	const bool backNoSkyDraw = zx::surfaces::ComputeBackDrawsNoSky((bs->rc.special & 0xff) == kNoSkyDraw,
		(bs->rc.MoreFlags & SECF_NOSKYWALLS) != 0, (seg->linedef->flags2 & ML2_NOSKYWALLS) != 0);
	zx::surfaces::SkyWallQuad q;
	if (ceilingOut)
	{
		zx::surfaces::SkyTopIn t = {};
		t.frontSky = fs->rc.GetTexture(sector_t::ceiling) == skyflatnum;
		t.backSky = bs->rc.GetTexture(sector_t::ceiling) == skyflatnum;
		t.backNoSkyDraw = backNoSkyDraw;
		t.backOpen = backOpen || bs->transdoor;
		t.icarus = bs->rc.floorplane.a == 0 && bs->rc.floorplane.b == 0 && fs->rc.floorplane.a == 0 && fs->rc.floorplane.b == 0 &&
			bs->rc.GetPlaneTexZ(sector_t::floor) == fs->rc.GetPlaneTexZ(sector_t::floor) + FRACUNIT;
		// [rc4l] SkyTop reads the side's textures only for Icarus's door, so their lookups wait for one.
		if (t.icarus)
		{
			t.hasBottom = HasTexture(seg->sidedef, side_t::bottom);
			t.midExists = TexMan(seg->sidedef->rc.GetTexture(side_t::mid)) != NULL;
			t.dontPegTop = (seg->linedef->rc.flags & ML_DONTPEGTOP) != 0;
			t.midOffsetDown = seg->sidedef->rc.GetTextureYOffset(side_t::mid) > 0;
			t.backCeilingPlusMid = FIXED2FLOAT(backCeil2 + seg->sidedef->rc.GetTextureYOffset(side_t::mid));
		}
		t.zceil[0] = zceil[0]; t.zceil[1] = zceil[1];
		t.backCeiling[0] = FIXED2FLOAT(backCeil1);
		t.backCeiling[1] = FIXED2FLOAT(backCeil2);
		t.frontReflect = fs->rc.GetReflect(sector_t::ceiling) > 0;
		t.backReflectSameHeight = bs->rc.GetReflect(sector_t::ceiling) > 0 && bs->rc.ceilingplane.d == fs->rc.ceilingplane.d;
		// [Doruk-Aksoy] HWWall::SkyTop raises an EE portal's wall on every line, the same portal behind or not.
		t.frontPortal = fs->StackOf(sector_t::ceiling) != NULL || ceilingHorizon;
		t.samePortal = !ceilingHorizon && fs->StackOf(sector_t::ceiling) == bs->StackOf(sector_t::ceiling);
		if (zx::surfaces::ComputeSkyTop(t, q)) SkyPlane(fs, sector_t::ceiling, x1, y1, x2, y2, q, special, out);
	}
	if (floorOut)
	{
		zx::surfaces::SkyBottomIn b;
		b.frontSky = fs->rc.GetTexture(sector_t::floor) == skyflatnum;
		b.backSky = bs->rc.GetTexture(sector_t::floor) == skyflatnum;
		b.backNoSkyDraw = backNoSkyDraw;
		b.bottomNull = !HasTexture(seg->sidedef, side_t::bottom);
		b.backOpen = backOpen;
		b.eyeBelowBackFloor = bs->rc.floorplane.ZatPoint(FIXED2FLOAT(viewx), FIXED2FLOAT(viewy)) > FIXED2FLOAT(viewz);
		b.zfloor[0] = zfloor[0]; b.zfloor[1] = zfloor[1];
		b.backFloor[0] = FIXED2FLOAT(backFloor1);
		b.backFloor[1] = FIXED2FLOAT(backFloor2);
		b.frontReflect = fs->rc.GetReflect(sector_t::floor) > 0;
		b.backReflectSameHeight = bs->rc.GetReflect(sector_t::floor) > 0 && bs->rc.floorplane.d == fs->rc.floorplane.d;
		b.frontPortal = fs->StackOf(sector_t::floor) != NULL || floorHorizon;
		b.samePortal = !floorHorizon && fs->StackOf(sector_t::floor) == bs->StackOf(sector_t::floor);
		if (zx::surfaces::ComputeSkyBottom(b, q)) SkyPlane(fs, sector_t::floor, x1, y1, x2, y2, q, special, out);
	}
	if (lineportal) PushSkyEvent(out, SkyEvent::kLinePortal, x1, y1, x2, y2, zfloor, zceil).mirror = seg->linedef;
}

// [rc4l] GLMirrorPortal::ClipSeg and ClipSubsector: in a mirror's walk, whatever lies wholly behind the mirror.
bool BehindMirror(const vertex_t *v) { return BehindLine(v->rc.x, v->rc.y, g_spec.mirror); }

// [Doruk-Aksoy] And a line crossing the mirror's plane between the reflected eye and the glass, which would shut off the walk (SSNX MAP16's window frames), or through a line portal the same of its destination.
bool MirrorSkipsLine(const line_t *l)
{
	const line_t *const m = g_spec.mirror;
	const zx::visibility::MirrorLine line = { l->v1->rc.x.Raw(), l->v1->rc.y.Raw(), l->v2->rc.x.Raw(), l->v2->rc.y.Raw() };
	const zx::visibility::MirrorLine mirror = { m->v1->rc.x.Raw(), m->v1->rc.y.Raw(), m->v2->rc.x.Raw(), m->v2->rc.y.Raw() };
	return zx::visibility::ComputeMirrorSkipsLine(line, mirror, viewx.Raw(), viewy.Raw());
}

bool SubsectorBehindMirror(subsector_t *sub)
{
	for (DWORD i = 0; i < sub->numlines; i++)
		if (!BehindMirror(sub->firstline[i].v1)) return false;
	return true;
}

// [rc4l] What a walk keeps per subsector it reached beyond reaching it: particles to hand over, and a flats pass that must run in walk order.
enum { kSubParticles = 1, kSubFlats = 2 };

// [rc4l] A seg DeriveSkyWalls built something of, kept by the slice that saw it: its place in the walk, and its events in the slice's list.
struct DeriveCandidate
{
	unsigned long long key;
	seg_t *seg;
	int first, count;
};

// [rc4l] One slice of a walk: a clipper open only over its share of the view, its own view area, the ranks it reached in order, its sky-wall candidates in walk order and their events, and what it counted.
struct Slice
{
	ClipRanges clip;
	area_t area;
	std::vector<int> ranks;
	std::vector<DeriveCandidate> derive;
	std::vector<SkyEvent> events;
	size_t cursor;
	long long tried, facing, open;
	double ms;
	// [rc4l] The first line into a height transfer it saw, by walk key, which decides the walk's view area.
	unsigned long long firstTransfer;
	seg_t *firstTransferSeg;
	// [rc4l] The lines to map and the subsectors and sectors to mark seen, marked once the walk is final.
	std::vector<int> mapLines;
	std::vector<int> drawnSubs;
	std::vector<int> drawnSectors;
	// [Doruk-Aksoy] The sidedefs it saw, each as often as a seg of it showed, and the sidedefs and sectors it was the first to see this frame, or among them.
	std::vector<int> sides, seenSides, seenSectors;
	// [rc4l] The sidedefs it saw that carry decals, each as often as a seg of it showed.
	std::vector<int> decalSides;
};

// [Doruk-Aksoy] What turns most segs down, packed: its ends (raw) and what it is; a seg, its vertices and its side are read only for one that shows.
enum : unsigned char { kSegNoLine = 1, kSegMoves = 2 };   // [Doruk-Aksoy] a miniseg, and an end a polyobject carries, read where it stands
struct WalkSeg { long long x1, y1, x2, y2; unsigned char kind; };
std::vector<WalkSeg> g_segEnds;
// [Doruk-Aksoy] A node as the walk reads it: its partition, its children's boxes (ComputeWalkBoxes), its children (a subsector as ~index) and their subsector counts.
struct WalkNode { fixed_t x, y, dx, dy; int box[2][4], child[2], leaves[2]; };
std::vector<WalkNode> g_walkNodes;
std::vector<Slice> g_slices;
// [rc4l] Per subsector its sector.
std::vector<int> g_subSector;
// [rc4l] Per node and per subsector the node above it and which of its children it is (parent * 2 + child), -1 at the root.
std::vector<int> g_nodeUp, g_subUp;
// [rc4l] The seg the player's last sliced walk switched its view area at, guessed to be where this one does.
seg_t *g_lastTransfer = NULL;
int g_transferReruns = 0;
// [rc4l] Per rank the subsector there; per subsector its flags and its view areas that walk (SubState).
zx::jobs::OrderedMarks g_ranks;   // [Doruk-Aksoy] the ranks a replay is about to visit
// [rc4l] The walk a rank last had a sky or stacked wall candidate in, so the replay skips the ranks that have none without asking every slice.
zx::jobs::SharedArray<unsigned> g_rankDerived;
zx::jobs::SharedArray<int> g_rankSub;
zx::jobs::SharedArray<unsigned> g_subState;
unsigned SubState(unsigned char flags, area_t in, area_t out) { return flags | (unsigned)in << 8 | (unsigned)out << 16; }
// [rc4l] Per linedef the walk key of the first seg a deriving walk saw of it, under the walk's epoch: GL builds a line's walls from that seg alone.
zx::jobs::SharedArray<unsigned long long> g_lineFirst;
unsigned g_walkStamp = 0;
// [rc4l] Per sector the walk that last put it in g_sectorOrder.
std::vector<unsigned> g_sectorWalked;
// [Doruk-Aksoy] A polyobject subsector's BSP and its segs numbered in the order it is walked front to back from this walk's eye, so every slice keys them alike.
struct PolyWalk
{
	zx::jobs::LaneOnce once;
	const FMiniBSP *bsp = NULL;
	std::vector<unsigned short> pos;
};
// [Doruk-Aksoy] By gamecopy::PolyCellOf, each made by the first slice to enter its subsector; g_polyWalk numbers the walks.
std::vector<std::unique_ptr<PolyWalk> > g_polyWalks;
unsigned g_polyWalk = 0;
// [rc4l] The subsectors, then the sidedefs, a walk reached, for its slot.
std::vector<int> g_published;
// [rc4l] The level the arrays above were sized for.
int g_arraysFor[6] = { -1, -1, -1, -1, -1, -1 };

const int kKeyEpochShift = 40;
const unsigned long long kKeyEpochMask = 0xffffffull << kKeyEpochShift;

// [rc4l] A seg's place in a walk: the walk's epoch, its subsector's rank, and its place in the subsector.
unsigned long long WalkKey(int rank, int pos)
{
	return ((unsigned long long)(g_walkStamp & 0xffffff) << kKeyEpochShift) | ((unsigned long long)rank << 16) | (unsigned)pos;
}

int KeyRank(unsigned long long key) { return int((key >> 16) & 0xffffff); }

// [rc4l] Marks a subsector, sector or line seen now, or, from a lane, keeps it for after the walk; the renderer's own bits, which features/gamecopy merges into the live map between tics.
void SetSeen(zx::gamecopy::SeenKind kind, int index, bool direct, std::vector<int> &later)
{
	if (zx::gamecopy::Seen(kind, index)) return;
	if (direct) zx::gamecopy::MarkSeen(kind, index);
	else later.push_back(index);
}

// [rc4l] A slice's walk on one lane: the slice, and whether it is the walk's only slice, on the main thread, which marks what it sees itself and keeps its own view area; slices instead switch from `initial` to `switchTo` at `switchKey`, where the walk found its first line into a height transfer.
struct ClipWalk
{
	Slice *slice;
	bool direct;
	unsigned long long switchKey;
	area_t initial, switchTo;
	int index, count;   // [Doruk-Aksoy] which slice of how many
};

unsigned EyeAngle(long long x, long long y) { return ComputePseudoAngle((double)(x - g_viewx), (double)(y - g_viewy)); }

// [rc4l] From the copy's vertices, which a polyobject's blend moves.
unsigned VertexAngle(const vertex_t *v) { return EyeAngle(v->rc.x.Raw(), v->rc.y.Raw()); }

// [Doruk-Aksoy] The pseudo-angles of the level's segs one after another, an end the last seg shared not worked out again, as a subsector's segs run on.
struct SegAngles
{
	long long x = 0, y = 0;
	unsigned angle = 0;
	bool have = false;
	// [rc4l] From the seg's v2 to its v1, as the clipper takes a seg facing the eye.
	void Of(int seg, unsigned &start, unsigned &end)
	{
		const WalkSeg &s = g_segEnds[seg];
		if (s.kind & kSegMoves)
		{
			start = VertexAngle(segs[seg].v2);
			end = VertexAngle(segs[seg].v1);
			have = false;
			return;
		}
		end = have && s.x1 == x && s.y1 == y ? angle : EyeAngle(s.x1, s.y1);
		start = angle = EyeAngle(x = s.x2, y = s.y2);
		have = true;
	}
};

bool BoxVisible(const ClipRanges &clip, const fixed_t *bbox)
{
	const long long box[4] = { bbox[0].Raw(), bbox[1].Raw(), bbox[2].Raw(), bbox[3].Raw() };
	return ComputeBoxVisible(clip, g_viewx, g_viewy, box);
}

// [rc4l] Whether DeriveSkyWalls makes anything of this seg seen from front sector `fs`: a sky or stacked plane on that side, an untextured or portal-copying one-sided wall, or the player's mirror.
bool SkyWallsPossible(seg_t *seg, sector_t *fs)
{
	if (fs->rc.GetTexture(sector_t::ceiling) == skyflatnum || fs->StackOf(sector_t::ceiling) != NULL ||
		fs->rc.GetTexture(sector_t::floor) == skyflatnum || fs->StackOf(sector_t::floor) != NULL) return true;
	if (IsHorizon(zx::gamecopy::PlaneHorizonOf(fs, sector_t::ceiling)) || IsHorizon(zx::gamecopy::PlaneHorizonOf(fs, sector_t::floor))) return true;
	const int special = seg->linedef->rc.special;
	const bool oneSided = special == Line_Horizon || !seg->backsector || !(seg->linedef->rc.flags & (ML_TWOSIDED | ML_3DMIDTEX));
	if (zx::portaltable::ComputeWallShowsPortal(oneSided, special, seg->linedef->rc.portaltransferred)) return true;
	if (WalksThroughWindow(seg)) return true;
	if (!oneSided || special == Line_Horizon) return false;
	return !HasTexture(seg->sidedef, side_t::mid) || (special == Line_Mirror && FindsMirrors() && r_mirrors);
}

// [rc4l] A deriving walk saw a seg of `line` at `key`; the line keeps the earliest.
void NoteLineSeg(int line, unsigned long long key, bool direct)
{
	if (!direct)
	{
		g_lineFirst.LowerWithin(line, key, kKeyEpochMask);
		return;
	}
	const unsigned long long old = g_lineFirst.Load(line);
	if (((old ^ key) & kKeyEpochMask) != 0 || key < old) g_lineFirst.Store(line, key);
}

// [Doruk-Aksoy] Whether a mirror's walk leaves the seg out; a miniseg has no line to test, so it goes by its own ends.
bool MirrorSkipsSeg(const seg_t *seg) { return seg->linedef != NULL ? MirrorSkipsLine(seg->linedef) : BehindMirror(seg->v1) && BehindMirror(seg->v2); }

// [Doruk-Aksoy] Whether a seg between these angles faces the eye and shows past the slice's clipper.
bool SegShows(Slice &slice, unsigned startAngle, unsigned endAngle)
{
	slice.tried++;
	// [rc4l] Backface culling: GL draws a seg only from its front.
	if (startAngle - endAngle < 0x80000000u) return false;
	slice.facing++;
	return slice.clip.SafeCheckRange(startAngle, endAngle);
}

// [rc4l] AddLine: what a seg the slice sees (SegShows) hides, and what seeing it marks; `polyPass` is the polyobjects' own BSP, the level's segs leaving a polyobject's sides to it as GL's DoSubsector does.
void SeeSeg(ClipWalk &w, seg_t *seg, unsigned startAngle, unsigned endAngle, bool polyPass, subsector_t *sub, sector_t *front, int rank, int pos, bool &drawn)
{
	Slice &slice = *w.slice;
	if (!polyPass && seg->sidedef != NULL && (seg->sidedef->rc.Flags & WALLF_POLYOBJ)) return;
	if (seg->sidedef == NULL)
	{
		if (!drawn) { drawn = true; SetSeen(zx::gamecopy::kSeenSubsector, int(sub - subsectors), w.direct, slice.drawnSubs); }
		return;
	}
	slice.open++;
	if (!drawn) { drawn = true; SetSeen(zx::gamecopy::kSeenSubsector, int(sub - subsectors), w.direct, slice.drawnSubs); }
	const int side = int(seg->sidedef - sides);
	slice.sides.push_back(side);
	int decals;
	if (zx::gamecopy::SideDecals(side, decals) != NULL) slice.decalSides.push_back(side);
	if (g_sideSeen.Load(side) != g_seenFrame)
	{
		g_sideSeen.Store(side, g_seenFrame);
		slice.seenSides.push_back(side);
		SeeSector(seg->frontsector, slice.seenSectors);
		SeeSector(seg->backsector, slice.seenSectors);
		// [Doruk-Aksoy] The far sector cuts a one-sided window, so its move bakes this wall again.
		if (zx::surfaces::IsPortalWindow(seg)) SeeSector(lines[seg->linedef->rc.portaldest].frontsector, slice.seenSectors);
	}
	const bool polyobj = (seg->sidedef->rc.Flags & WALLF_POLYOBJ) != 0;
	const unsigned long long key = WalkKey(rank, pos);
	sector_t bs;
	sector_t *back = NULL;
	if (!seg->backsector) slice.clip.SafeAddClipRange(startAngle, endAngle);
	else if (polyobj || front->sectornum == seg->backsector->sectornum) back = front;
	else
	{
		if (w.direct) CheckViewArea(slice.area, seg);
		else
		{
			if (w.initial == area_default && key < slice.firstTransfer && EntersTransfer(seg))
			{
				slice.firstTransfer = key;
				slice.firstTransferSeg = seg;
			}
			slice.area = key >= w.switchKey ? w.switchTo : w.initial;
		}
		back = zx::fakeflat::RcFakeFlat(seg->backsector, &bs, slice.area, true);
		if (LineCloses(seg->sidedef, front, back)) slice.clip.SafeAddClipRange(startAngle, endAngle);
	}
	// [rc4l] A two-sided line inside one sector with no middle texture shows nothing, and GL leaves it unmapped.
	// [Doruk-Aksoy] Unless it is a line portal's window.
	if (seg->backsector != NULL && !polyobj && front->sectornum == seg->backsector->sectornum && !HasTexture(seg->sidedef, side_t::mid) && !zx::surfaces::IsPortalWindow(seg)) return;
	// [rc4l] The automap reveals what the player has seen.
	SetSeen(zx::gamecopy::kSeenLine, int(seg->linedef - lines), w.direct, slice.mapLines);   // [rc4l] which the automap, saves and bots read
	if (!g_deriving) return;
	if (!polyobj) NoteLineSeg(int(seg->linedef - lines), key, w.direct);
	if (!SkyWallsPossible(seg, front)) return;
	DeriveCandidate c = { key, seg, (int)slice.events.size(), 0 };
	DeriveSkyWalls(seg, front, back, sub, slice.events);
	c.count = (int)slice.events.size() - c.first;
	if (c.count == 0) return;
	slice.derive.push_back(c);
	g_rankDerived.Store(rank, g_walkStamp);
}

// [rc4l] Number a polyobject BSP's segs in the order it is walked front to back from the eye.
void NumberPolySegs(void *node, const FMiniBSP *poly, std::vector<unsigned short> &pos, int &next)
{
	while (!((size_t)node & 1))
	{
		node_t *bsp = (node_t *)node;
		const int side = R_PointOnSide(viewx, viewy, bsp);
		NumberPolySegs(bsp->children[side], poly, pos, next);
		node = bsp->children[side ^ 1];
	}
	const subsector_t *leaf = (subsector_t *)((BYTE *)node - 1);
	for (DWORD i = 0; i < leaf->numlines; i++)
		if (leaf->firstline[i].linedef) pos[leaf->firstline + i - &poly->Segs[0]] = (unsigned short)next++;
}

// [Doruk-Aksoy] A polyobject BSP's root as a node's child: its last node, or its one subsector.
void *PolyRoot(const FMiniBSP &poly)
{
	return poly.Nodes.Size() == 0 ? (void *)((BYTE *)&poly.Subsectors[0] + 1) : (void *)&poly.Nodes.Last();
}

// [Doruk-Aksoy] A polyobject cell's BSP numbered from this walk's eye, by the first slice to ask.
const PolyWalk &PolyWalkIn(int cell)
{
	PolyWalk &poly = *g_polyWalks[cell];
	poly.once.Ensure(g_polyWalk, [&] {
		poly.bsp = &zx::gamecopy::PolyBSPIn(cell);
		poly.pos.assign(poly.bsp->Segs.Size() + 1, 0);
		int next = 0;
		NumberPolySegs(PolyRoot(*poly.bsp), poly.bsp, poly.pos, next);
	});
	return poly;
}

// [Doruk-Aksoy] Starts a walk's polyobject BSPs over, before any slice enters one.
void PreparePolyobjs()
{
	g_polyWalk++;
	while ((int)g_polyWalks.size() < zx::gamecopy::PolyCells()) g_polyWalks.emplace_back(new PolyWalk());
}

// [rc4l] UnclipSubsector: a subsector a stacked view's portal covers was seen from the other side, so the clipper opens over its segs.
void UnclipSubsector(ClipWalk &w, subsector_t *sub)
{
	const int first = int(sub->firstline - segs);
	SegAngles angles;
	for (int i = 0; i < (int)sub->numlines; i++)
	{
		unsigned startAngle, endAngle;
		angles.Of(first + i, startAngle, endAngle);
		if (startAngle - endAngle >= 0x80000000u) w.slice->clip.SafeRemoveClipRange(startAngle, endAngle);
	}
}

void ClipPolyNode(ClipWalk &w, void *node, subsector_t *sub, sector_t *front, int rank, const PolyWalk &poly, bool &drawn)
{
	while (!((size_t)node & 1))
	{
		node_t *bsp = (node_t *)node;
		int side = R_PointOnSide(viewx, viewy, bsp);
		ClipPolyNode(w, bsp->children[side], sub, front, rank, poly, drawn);
		side ^= 1;
		if (!BoxVisible(w.slice->clip, bsp->bbox[side])) return;
		node = bsp->children[side];
	}
	const subsector_t *leaf = (subsector_t *)((BYTE *)node - 1);
	seg_t *line = leaf->firstline;
	for (int count = leaf->numlines; count--; line++)
	{
		if (line->linedef == NULL || (g_spec.mirror != NULL && MirrorSkipsSeg(line))) continue;
		const unsigned startAngle = VertexAngle(line->v2), endAngle = VertexAngle(line->v1);
		if (SegShows(*w.slice, startAngle, endAngle)) SeeSeg(w, line, startAngle, endAngle, true, sub, front, rank, poly.pos[line - &poly.bsp->Segs[0]], drawn);
	}
}

// [rc4l] The flats pass's part that needs no order: whether its ordered part has anything to feed the stacked views.
bool FlatsPassFirst(const ClipWalk &w, subsector_t *sub, sector_t *sector, sector_t *front)
{
	if (sub->numlines <= 2 && !(sub->hacked & 1)) return false;
	if (sector->heightsec && !(sector->heightsec->rc.MoreFlags & SECF_IGNOREHEIGHTSEC) && w.slice->area == area_default) return false;
	// [rc4l] One slice's view area can change as it goes, so walk order decides what a subsector's height transfer shows.
	if (w.direct) return true;
	sector_t fake;
	const sector_t *flat = sector != sub->render_sector ? zx::fakeflat::RcFakeFlat(sub->render_sector, &fake, w.slice->area, false) : front;
	return flat->StackOf(sector_t::ceiling) != NULL || flat->StackOf(sector_t::floor) != NULL;
}

void ClipSubsector(ClipWalk &w, subsector_t *sub, int rank)
{
	sector_t *sector = sub->sector;
	if (!sector) return;
	if (!(currentmapsection[sub->mapsection >> 3] & (1 << (sub->mapsection & 7)))) return;
	const int si = int(sub - subsectors);
	if (g_spec.covered != NULL && g_spec.covered[si]) UnclipSubsector(w, sub);
	if (w.slice->clip.Blocked()) return;   // [Doruk-Aksoy] a stacked view seen from outside it, which nothing it covers has opened yet
	if (g_spec.mirror != NULL && SubsectorBehindMirror(sub)) return;
	Slice &slice = *w.slice;
	if (!w.direct) slice.area = rank > KeyRank(w.switchKey) ? w.switchTo : w.initial;
	g_rankSub.Store(rank, si);
	const area_t areaIn = slice.area;
	slice.ranks.push_back(rank);
	if (g_subSeen.Load(si) != g_seenFrame)
	{
		g_subSeen.Store(si, g_seenFrame);
		SeeSector(sector, slice.seenSectors);
		SeeSector(sub->render_sector, slice.seenSectors);
		int fills = 0;
		const zx::levelmesh::FakePlane *fill = zx::levelmesh::FakePlanesFor(si, fills);
		for (int k = 0; k < fills; k++) SeeSector(&sectors[fill[k].model], slice.seenSectors);
	}
	SetSeen(zx::gamecopy::kSeenSector, int(sector - sectors), w.direct, slice.drawnSectors);   // [rc4l] which the automap reads
	unsigned char flags = 0;
	if (g_spec.particles != NULL && zx::gamecopy::FirstParticleIn(si) != NO_PARTICLE) flags |= kSubParticles;
	sector_t fake;
	sector_t *front = zx::fakeflat::RcFakeFlat(sector, &fake, slice.area, false);
	bool drawn = zx::gamecopy::Seen(zx::gamecopy::kSeenSubsector, si);
	// [Doruk-Aksoy] The render copy's polyobject BSP.
	const int cell = zx::gamecopy::PolyCellOf(si);
	if (cell >= 0)
	{
		const PolyWalk &poly = PolyWalkIn(cell);
		ClipPolyNode(w, PolyRoot(*poly.bsp), sub, front, rank, poly, drawn);
	}
	else
	{
		const int first = int(sub->firstline - segs);
		SegAngles angles;
		for (int i = 0; i < (int)sub->numlines; i++)
		{
			// [rc4l] A miniseg only marks its subsector seen, so once it is seen they are passed over.
			if (drawn && (g_segEnds[first + i].kind & kSegNoLine)) continue;
			if (g_spec.mirror != NULL && MirrorSkipsSeg(&segs[first + i])) continue;
			unsigned startAngle, endAngle;
			angles.Of(first + i, startAngle, endAngle);
			if (SegShows(slice, startAngle, endAngle)) SeeSeg(w, &segs[first + i], startAngle, endAngle, false, sub, front, rank, i, drawn);
		}
	}
	if (!w.direct) slice.area = w.switchKey != ~0ull && rank >= KeyRank(w.switchKey) ? w.switchTo : w.initial;
	if (FindsStacks() && FlatsPassFirst(w, sub, sector, front)) flags |= kSubFlats;
	g_subState.Store(si, SubState(flags, areaIn, slice.area));
}

// [rc4l] Whether the walk goes into child `side` of node `at`: GL's test of the child's box.
bool EnterBox(ClipWalk &w, int at, int side)
{
	const int *b = g_walkNodes[at].box[side];
	const long long box[4] = { b[0] * 65536LL, b[1] * 65536LL, b[2] * 65536LL, b[3] * 65536LL };
	unsigned start, end;
	if (!ComputeBoxAngles(g_viewx, g_viewy, box, start, end) || w.slice->clip.SafeCheckRange(start, end)) return true;
	if (g_spec.nodeCovered == NULL || !g_spec.nodeCovered[at]) return false;
	if (ComputeCoveredEntered(w.slice->clip, g_clip, start, end, at, w.index, w.count)) return true;
	w.slice->clip.Opened();
	return false;
}

int PointOnSide(const WalkNode &n) { return R_PointOnPartition(viewx, viewy, n.x, n.y, n.dx, n.dy); }

// [Doruk-Aksoy] The subsectors under `node`, or the one ~node is, from the eye outward.
void ClipNode(ClipWalk &w, int node, int rank)
{
	while (node >= 0)
	{
		const WalkNode &n = g_walkNodes[node];
		int side = PointOnSide(n);
		ClipNode(w, n.child[side], rank);
		rank += n.leaves[side];
		side ^= 1;
		if (!EnterBox(w, node, side)) return;
		node = n.child[side];
	}
	ClipSubsector(w, &subsectors[~node], rank);
}

// [rc4l] One slice's share of the walk.
void ClipInto(int index, int count, unsigned long long switchKey, area_t switchTo)
{
	Slice &slice = g_slices[index];
	cycle_t clock;
	clock.Reset();
	clock.Clock();
	ClipWalk w = { &slice, count == 1, switchKey, slice.area, switchTo, index, count };
	ClipNode(w, numnodes == 0 ? ~0 : numnodes - 1, 0);
	clock.Unclock();
	slice.ms = clock.TimeMS();
}

// [rc4l] GL's flats pass for a subsector (DoSubsector, GLFlat::ProcessSector), as far as stacked views need it: the subsectors that open into a stacked plane.
void FlatsPass(subsector_t *sub, sector_t *sector)
{
	if (sub->numlines <= 2 && !(sub->hacked & 1)) return;
	if (sector->heightsec && !(sector->heightsec->rc.MoreFlags & SECF_IGNOREHEIGHTSEC) && in_area == area_default) return;
	sector_t fake;
	sector_t *flat = g_sector;
	if (sector != sub->render_sector) flat = zx::fakeflat::RcFakeFlat(sub->render_sector, &fake, false);
	if (flat->StackOf(sector_t::ceiling) != NULL) PortalFor(flat->StackOf(sector_t::ceiling), -1).subs.push_back(sub);
	if (flat->StackOf(sector_t::floor) != NULL) PortalFor(flat->StackOf(sector_t::floor), -1).subs.push_back(sub);
}

// [rc4l] A slice's candidate and the slice it is in.
struct CandidateRef { int slice, index; };
std::vector<CandidateRef> g_rankCandidates;

// [rc4l] The candidates every slice found at `rank` that build anything, in walk order, taken off the slices' cursors: a polyobject's every seg, and each line's first seen seg, once however many slices saw it.
void TakeRankCandidates(int rank, int count)
{
	g_rankCandidates.clear();
	if (g_rankDerived.Load(rank) != g_walkStamp) return;
	for (int k = 0; k < count; k++)
	{
		Slice &sl = g_slices[k];
		for (; sl.cursor < sl.derive.size() && KeyRank(sl.derive[sl.cursor].key) == rank; sl.cursor++)
		{
			const DeriveCandidate &c = sl.derive[sl.cursor];
			if (!(c.seg->sidedef->rc.Flags & WALLF_POLYOBJ) && g_lineFirst.Load(c.seg->linedef - lines) != c.key) continue;
			// [rc4l] Slices hand in rising key order, so an insertion keeps the few here sorted and meets a repeat beside its twin.
			const CandidateRef ref = { k, (int)sl.cursor };
			size_t at = g_rankCandidates.size();
			while (at > 0 && g_slices[g_rankCandidates[at - 1].slice].derive[g_rankCandidates[at - 1].index].key > c.key) at--;
			if (at > 0 && g_slices[g_rankCandidates[at - 1].slice].derive[g_rankCandidates[at - 1].index].key == c.key) continue;
			g_rankCandidates.insert(g_rankCandidates.begin() + at, ref);
		}
	}
}

// [Doruk-Aksoy] Whether the walk in progress notes the reflective planes it reaches (AddViewReflector), as a mirror's does when the level has any.
bool g_noteReflectors = false;

bool Reflects(const sector_t *s) { return s->rc.GetReflect(sector_t::floor) > 0 || s->rc.GetReflect(sector_t::ceiling) > 0; }

// [Doruk-Aksoy] Whether any sector reflects this frame, which a script can change, asked once a frame.
bool AnyReflectorNow()
{
	static unsigned askedFrame = 0;
	static bool any = false;
	if (askedFrame == g_seenFrame) return any;
	askedFrame = g_seenFrame;
	any = std::any_of(sectors, sectors + numsectors, [](const sector_t &s) { return Reflects(&s); });
	return any;
}

// [Doruk-Aksoy] The reflective sectors whose planes subsector si can show: its own, its height transfer's and those filling its holes.
void NoteReflectors(int si)
{
	const auto note = [](const sector_t *s) { if (s != NULL && Reflects(s)) zx::levelmesh::AddViewReflector(int(s - sectors)); };
	const subsector_t &sub = subsectors[si];
	note(sub.sector);
	note(sub.render_sector);
	if (sub.render_sector != NULL) note(sub.render_sector->heightsec);
	int fills = 0;
	const zx::levelmesh::FakePlane *fill = zx::levelmesh::FakePlanesFor(si, fills);
	for (int k = 0; k < fills; k++) note(&sectors[fill[k].model]);
}

// [rc4l] What only walk order decides, for a subsector reached at `rank` by `count` slices: the order sectors were first reached in, the particles, the sky and stacked walls of the lines first seen here, and the flats pass that feeds the stacked views.
void ReplayRank(int rank, int count)
{
	const int si = g_rankSub.Load(rank);
	if (g_spec.slot >= 0) g_published.push_back(si);
	if (g_noteReflectors) NoteReflectors(si);
	const int sec = g_subSector[si];
	g_walkSubs++;
	if (g_sectorWalked[sec] != g_walkStamp)
	{
		g_sectorWalked[sec] = g_walkStamp;
		g_sectorOrder.push_back(&sectors[sec]);
	}
	const unsigned state = g_subState.Load(si);
	const unsigned char flags = state & 0xff;
	subsector_t *sub = subsectors + si;
	sector_t fake;
	if (flags)
	{
		in_area = (area_t)(state >> 8 & 0xff);
		g_sector = zx::fakeflat::RcFakeFlat(sub->sector, &fake, false);
		g_sub = sub;
	}
	if (flags & kSubParticles) g_spec.particles(sub, g_sector);
	TakeRankCandidates(rank, count);
	for (size_t i = 0; i < g_rankCandidates.size(); i++)
	{
		const Slice &sl = g_slices[g_rankCandidates[i].slice];
		const DeriveCandidate &c = sl.derive[g_rankCandidates[i].index];
		for (int e = 0; e < c.count; e++) ApplySkyEvent(sl.events[c.first + e]);
	}
	if (!(flags & kSubFlats)) return;
	in_area = (area_t)(state >> 16);
	FlatsPass(sub, sub->sector);
}

// [rc4l] The level's sectors with a height transfer, found once a level, whose transfer may still be switched off.
std::vector<sector_t *> g_transferSectors;

// [rc4l] Whether a line the walk crosses could change its view area, which only a height transfer in force can do.
bool AnyTransferInForce()
{
	for (size_t i = 0; i < g_transferSectors.size(); i++) if (TransfersHeight(g_transferSectors[i])) return true;
	return false;
}

// [rc4l] The per-level arrays sized and the BSP's coverage nodes, leaf counts and subsector sectors worked out, once a level.
void EnsureLevelArrays()
{
	const int now[6] = { numsubsectors, numsides, numlines, numsectors, numnodes, numvertexes };
	if (!memcmp(now, g_arraysFor, sizeof(now)) && (int)g_subSector.size() == numsubsectors) return;
	memcpy(g_arraysFor, now, sizeof(now));
	g_coverageNodes.resize(numnodes);
	for (int i = 0; i < numnodes; i++)
		for (int c = 0; c < 2; c++)
		{
			void *child = nodes[i].children[c];
			g_coverageNodes[i].child[c] = ((size_t)child & 1)
				? ~int((subsector_t *)((BYTE *)child - 1) - subsectors) : int((node_t *)child - nodes);
		}
	g_nodeUp.assign(numnodes, -1);
	g_subUp.assign(numsubsectors, -1);
	for (int i = 0; i < numnodes; i++)
		for (int c = 0; c < 2; c++)
		{
			const int child = g_coverageNodes[i].child[c];
			if (child >= 0) g_nodeUp[child] = i * 2 + c;
			else g_subUp[~child] = i * 2 + c;
		}
	std::vector<long long> boxes(numnodes * 8), points(numsegs * 4);
	for (int i = 0; i < numnodes; i++)
		for (int c = 0; c < 2; c++)
			for (int e = 0; e < 4; e++) boxes[(i * 2 + c) * 4 + e] = nodes[i].bbox[c][e].Raw();
	for (int i = 0; i < numsegs; i++)
	{
		const long long p[4] = { segs[i].v1->x.Raw(), segs[i].v1->y.Raw(), segs[i].v2->x.Raw(), segs[i].v2->y.Raw() };
		memcpy(&points[i * 4], p, sizeof(p));
	}
	std::vector<int> subFirst(numsubsectors), subCount(numsubsectors);
	for (int i = 0; i < numsubsectors; i++)
	{
		subFirst[i] = int(subsectors[i].firstline - segs);
		subCount[i] = int(subsectors[i].numlines);
	}
	std::vector<int> walkBoxes, leaves;
	ComputeWalkBoxes(numnodes ? &g_nodeUp[0] : NULL, numsubsectors ? &g_subUp[0] : NULL, numsubsectors, numsubsectors ? &subFirst[0] : NULL,
		numsubsectors ? &subCount[0] : NULL, numsegs ? &points[0] : NULL, numnodes ? &boxes[0] : NULL, numnodes * 2, walkBoxes);
	ComputeLeafCounts(numnodes ? &g_coverageNodes[0] : NULL, numnodes, leaves);
	g_walkNodes.resize(numnodes);
	for (int i = 0; i < numnodes; i++)
	{
		WalkNode &n = g_walkNodes[i];
		n.x = nodes[i].x; n.y = nodes[i].y; n.dx = nodes[i].dx; n.dy = nodes[i].dy;
		memcpy(n.box, &walkBoxes[(size_t)i * 8], sizeof(n.box));
		for (int c = 0; c < 2; c++)
		{
			n.child[c] = g_coverageNodes[i].child[c];
			n.leaves[c] = n.child[c] < 0 ? 1 : leaves[n.child[c]];
		}
	}
	std::vector<unsigned char> moves(numvertexes, 0);
	for (int p = 0; p < po_NumPolyobjs; p++)
		for (unsigned k = 0; k < polyobjs[p].Vertices.Size(); k++)
		{
			const ptrdiff_t v = zx::gamecopy::ComputeIndexIn(polyobjs[p].Vertices[k], vertexes, numvertexes);
			if (v >= 0) moves[v] = 1;
		}
	g_segEnds.resize(numsegs);
	for (int i = 0; i < numsegs; i++)
	{
		const long long *const p = &points[(size_t)i * 4];
		const unsigned char kind = (segs[i].linedef == NULL ? kSegNoLine : 0) | (moves[segs[i].v1 - vertexes] || moves[segs[i].v2 - vertexes] ? kSegMoves : 0);
		g_segEnds[i] = { p[0], p[1], p[2], p[3], kind };
	}
	g_playerSlices = ViewSlices();
	g_viewSlices.clear();
	g_lastTransfer = NULL;
	g_subSector.assign(numsubsectors, 0);
	for (int i = 0; i < numsubsectors; i++) g_subSector[i] = subsectors[i].sector ? subsectors[i].sector->sectornum : 0;
	g_transferSectors.clear();
	for (int i = 0; i < numsectors; i++) if (sectors[i].heightsec != NULL) g_transferSectors.push_back(&sectors[i]);
	g_ranks.Clear();
	g_ranks.Grow(numsubsectors);
	g_rankDerived.Resize(numsubsectors, 0);
	g_rankSub.Resize(numsubsectors, 0);
	g_subState.Resize(numsubsectors, 0);
	g_lineFirst.Resize(numlines, 0);
	g_sectorWalked.assign(numsectors, 0);
	g_subSeen.Resize(numsubsectors, 0);
	g_sideSeen.Resize(numsides, 0);
	g_sectorSeen.Resize(numsectors, 0);
	g_sideNoted.Clear();
	g_sideNoted.Grow(numsides);
	g_sectorNoted.Clear();
	g_sectorNoted.Grow(numsectors);
}

// [rc4l] The next walk's stamp; at a wrap of the stamp or its key epoch every mark goes, so an old one cannot read as this walk's.
void NextWalkStamp()
{
	if (++g_walkStamp == 0 || (g_walkStamp & 0xffffff) == 0)
	{
		g_rankDerived.Fill(0);
		g_lineFirst.Fill(0);
		g_sectorWalked.assign(g_sectorWalked.size(), 0);
		g_walkStamp++;
	}
}

// [rc4l] The view area a sliced walk switches to, and the walk key it switches at (none: ~0).
unsigned long long g_switchKey = ~0ull;
area_t g_switchTo = area_default;

// [rc4l] Set the first `count` slices up from the seed clipper g_clip, split at `bounds` when there are several, and clip them, on the job pool when there are several, their view area switching at g_switchKey.
void ClipSlices(int count, const unsigned *bounds)
{
	if ((int)g_slices.size() < count) g_slices.resize(count);
	for (int k = 0; k < count; k++)
	{
		Slice &s = g_slices[k];
		s.clip = g_clip;
		if (count > 1) ComputeSliceSeed(s.clip, bounds[k], bounds[k + 1]);
		s.area = in_area;
		s.ranks.clear();
		s.derive.clear();
		s.events.clear();
		s.tried = s.facing = s.open = 0;
		s.firstTransfer = ~0ull;
		s.firstTransferSeg = NULL;
		s.mapLines.clear();
		s.drawnSubs.clear();
		s.drawnSectors.clear();
		s.sides.clear();
		s.seenSides.clear();
		s.seenSectors.clear();
		s.decalSides.clear();
	}
	if (count == 1) ClipInto(0, 1, ~0ull, in_area);
	else
	{
		struct Run { int count; void operator()(int index, int) const { ClipInto(index, count, g_switchKey, g_switchTo); } } run = { count };
		ZX_ZONE("vis/clip");   // [rc4l] every slice's clip across the pool
		zx::jobs::Pool().ParallelFor(count, run);
	}
	// [Doruk-Aksoy] Kept now, since their stamps stand even when the slices are clipped again.
	for (int k = 0; k < count; k++)
	{
		for (int i : g_slices[k].seenSides) g_sideNoted.Mark(i);
		for (int i : g_slices[k].seenSectors) g_sectorNoted.Mark(i);
	}
}

// [rc4l] Every rank `count` slices reached, in walk order, to `visit`.
template <class F> void ForEachRank(int count, F visit)
{
	if (count == 1)
	{
		for (size_t i = 0; i < g_slices[0].ranks.size(); i++) visit(g_slices[0].ranks[i]);
		return;
	}
	for (int k = 0; k < count; k++)
		for (int r : g_slices[k].ranks) g_ranks.Mark(r);
	g_ranks.ComputeTake([&visit](size_t r) { visit(int(r)); });
}

// [rc4l] A subsector's rank from this eye: the leaves of every front child it lies behind on the way up.
int RankOf(int si)
{
	int rank = 0;
	for (int up = g_subUp[si]; up >= 0; up = g_nodeUp[up / 2])
	{
		const WalkNode &n = g_walkNodes[up / 2];
		const int front = PointOnSide(n);
		if ((up & 1) != front) rank += n.leaves[front];
	}
	return rank;
}

// [rc4l] Whether a remembered seg can still be where the view area switches: a seg of the level's own into a height transfer in force.
bool TransferStillHolds(const seg_t *seg)
{
	return seg != NULL && seg >= segs && seg < segs + numsegs && seg->sidedef != NULL && !(seg->sidedef->rc.Flags & WALLF_POLYOBJ) &&
		seg->backsector != NULL && seg->frontsector != seg->backsector && seg->Subsector != NULL && zx::gamecopy::PolyCellOf(int(seg->Subsector - subsectors)) < 0 &&
		EntersTransfer(seg);
}

// [rc4l] Clip the slices with the view area switching at `seg` (none: NULL), at its key from this walk's eye.
void ClipSwitchingAt(int count, const unsigned *bounds, seg_t *seg)
{
	NextWalkStamp();
	g_switchKey = ~0ull;
	g_switchTo = in_area;
	if (seg != NULL)
	{
		subsector_t *sub = seg->Subsector;
		const int si = int(sub - subsectors);
		const int cell = zx::gamecopy::PolyCellOf(si);
		const PolyWalk *const poly = cell >= 0 ? &PolyWalkIn(cell) : NULL;
		const int pos = poly != NULL ? poly->pos[seg - &poly->bsp->Segs[0]] : int(seg - sub->firstline);
		g_switchKey = WalkKey(RankOf(si), pos);
		g_switchTo = AreaAcross(seg);
	}
	ClipSlices(count, bounds);
}

// [rc4l] The first line into a height transfer the slices saw, by walk key.
seg_t *FirstTransfer(int count, unsigned long long &key)
{
	key = ~0ull;
	seg_t *seg = NULL;
	for (int k = 0; k < count; k++)
		if (g_slices[k].firstTransfer < key) { key = g_slices[k].firstTransfer; seg = g_slices[k].firstTransferSeg; }
	return seg;
}

// [rc4l] Slices on a level with a height transfer, the eye in the open: the first line into one switches the view area, so guess it is last walk's, clip, and clip again from what the slices saw until the guess holds, which takes at most three; the slice count it ended with, one if the guesses never held.
int ClipGuessingTransfer(int count, const unsigned *bounds)
{
	seg_t *guess = TransferStillHolds(g_lastTransfer) ? g_lastTransfer : NULL;
	for (int attempt = 0; attempt < 3; attempt++)
	{
		ClipSwitchingAt(count, bounds, guess);
		unsigned long long key;
		seg_t *first = FirstTransfer(count, key);
		if (key == g_switchKey)
		{
			g_lastTransfer = TransferStillHolds(guess) ? guess : NULL;
			return count;
		}
		// [rc4l] A line before the guess is the true first, being clipped in the open as one walk would; with none, or after it, try no switch.
		guess = key < g_switchKey ? first : NULL;
		g_transferReruns++;
	}
	g_lastTransfer = NULL;
	ClipSwitchingAt(1, NULL, NULL);
	return 1;
}

// [rc4l] One walk from the current eye, its clipper seeded in g_clip: clipped in `count` slices split at `bounds`, then what only walk order decides applied in that order.
void Walk(const WalkSpec &spec, int count = 1, const unsigned *bounds = NULL)
{
	g_spec = spec;
	g_deriving = spec.player || spec.skyList != zx::levelmesh::kSkyCaptureNone || spec.portals != NULL;
	g_sectorOrder.clear();
	g_noteReflectors = spec.mirror != NULL && AnyReflectorNow();
	g_viewx = viewx.Raw();
	g_viewy = viewy.Raw();
	EnsureLevelArrays();
	if (po_NumPolyobjs > 0) PreparePolyobjs();
	cycle_t clock;
	clock.Reset();
	clock.Clock();
	const area_t start = in_area;
	if (count > 1 && start == area_default && AnyTransferInForce()) count = ClipGuessingTransfer(count, bounds);
	else ClipSwitchingAt(count, bounds, NULL);
	clock.Unclock();
	g_clipMs += clock.TimeMS();
	if (count > 1)
	{
		// [rc4l] What the final clip saw, marked now that no clip of this walk will be thrown away.
		for (int k = 0; k < count; k++)
		{
			const Slice &sl = g_slices[k];
			for (int i : sl.mapLines) zx::gamecopy::MarkSeen(zx::gamecopy::kSeenLine, i);
			for (int i : sl.drawnSubs) zx::gamecopy::MarkSeen(zx::gamecopy::kSeenSubsector, i);
			for (int i : sl.drawnSectors) zx::gamecopy::MarkSeen(zx::gamecopy::kSeenSector, i);
		}
	}
	g_published.clear();
	// [rc4l] One slice keeps its own view area; slices end in the one they switched to.
	const area_t after = count == 1 ? g_slices[0].area : g_switchKey != ~0ull ? g_switchTo : start;
	for (int k = 0; k < count; k++) g_slices[k].cursor = 0;
	{
		ZX_ZONE("vis/replay");   // [rc4l] the serial replay of what only walk order decides
		ForEachRank(count, [count](int r) { ReplayRank(r, count); });
	}
	if (spec.slot >= 0)
	{
		for (int k = 0; k < count; k++)
			for (int side : g_slices[k].sides) g_published.push_back(numsubsectors + side);
		if (!g_published.empty()) zx::levelmesh::NoteSlotMarked(spec.slot, &g_published[0], (int)g_published.size());
	}
	in_area = after;
	g_decalSides.clear();
	for (int k = 0; k < count; k++)
	{
		g_walkSegs += g_slices[k].tried;
		g_walkFacing += g_slices[k].facing;
		g_walkOpen += g_slices[k].open;
		g_decalSides.insert(g_decalSides.end(), g_slices[k].decalSides.begin(), g_slices[k].decalSides.end());
	}
	std::sort(g_decalSides.begin(), g_decalSides.end());
	g_decalSides.erase(std::unique(g_decalSides.begin(), g_decalSides.end()), g_decalSides.end());
}

// [rc4l] The last walk's decal sidedefs to `hooks`, when it wants them.
void HandDecals(const WalkHooks *hooks)
{
	if (hooks != NULL && hooks->decals != NULL && !g_decalSides.empty()) hooks->decals(&g_decalSides[0], (int)g_decalSides.size());
}

// [Doruk-Aksoy] Walk in the slices `v` holds from the view's last walk, in one when that tried fewer than `least` segs, leaving there what the next one starts from; how many slices it took.
int WalkSliced(const WalkSpec &spec, ViewSlices &v, int least)
{
	EnsureLevelArrays();
	const int count = ComputeSliceCount(fua_vis_slices, zx::jobs::Pool().Workers() == 0 ? 1 : zx::jobs::Pool().Lanes(), kMaxSlices, v.tried, least);
	unsigned bounds[kMaxSlices + 1];
	if (count > 1)
	{
		if ((int)v.edges.size() != count + 1 || !fua_vis_balance)
		{
			v.edges.resize(count + 1);
			for (int k = 0; k <= count; k++) v.edges[k] = double(k) / count;
		}
		ComputeWalkSlices(viewangle, zx::viewsetup::CurrentView().frustumAngle, count, &v.edges[0], bounds);
		g_lastTransfer = v.transfer;
	}
	cycle_t clock;
	clock.Reset();
	clock.Clock();
	Walk(spec, count, bounds);
	clock.Unclock();
	v.walks++;
	v.slices += count;
	v.ms += clock.TimeMS();
	double slowest = 0;
	for (int k = 0; k < count; k++)
	{
		v.sliceMs += g_slices[k].ms;
		if (g_slices[k].ms > slowest) slowest = g_slices[k].ms;
	}
	v.slowestMs += slowest;
	// [Doruk-Aksoy] Every slice set up, though the walk may have fallen back to one.
	g_sliceWork.assign(count, 0);
	v.tried = 0;
	for (int k = 0; k < count; k++) v.tried += g_sliceWork[k] = g_slices[k].tried;
	if (count <= 1) return count;
	v.transfer = g_lastTransfer;
	if (!fua_vis_balance) return count;
	g_sliceNext.resize(count + 1);
	// [Doruk-Aksoy] Narrow enough for every slice to fit the window a stacked view is seen through.
	ComputeBalancedSlices(&v.edges[0], &g_sliceWork[0], count, 0.02 / count, &g_sliceNext[0]);
	v.edges.swap(g_sliceNext);
	return count;
}

// [Doruk-Aksoy] The segs another view's walk must try before slicing it is worth waking the lanes for.
const int kSliceLeast = 1500;

// [Doruk-Aksoy] The walk of view `id` of `kind`, `depth` views deep, which is not the player's own.
void WalkOtherView(const WalkSpec &spec, ViewKind kind, int id, int depth)
{
	if (!fua_vis_viewslices) { Walk(spec); return; }
	// [Doruk-Aksoy] First, since a new level drops every view's slices.
	EnsureLevelArrays();
	WalkSliced(spec, g_viewSlices[ComputeViewKey(kind, id, depth)], kSliceLeast);
}

// [Doruk-Aksoy] A mirror's or a skybox's walk, with the stacks its picture shows found when the level has any.
void WalkShowingStacks(WalkSpec &spec, ViewKind kind, int id, int depth)
{
	spec.showsStacks = zx::levelmesh::StackViewCapacity() > 0;
	WalkOtherView(spec, kind, id, depth);
}

// [rc4l] The sprite view inside a derived portal view, standing in for GL's mCurrentPortal and mViewActor there: no actor of its own, and in a mirror the mirror's clip; the rest is the outer view's.
const zx::viewsetup::SpriteViewProvider *g_outerView = NULL;
line_t *g_viewMirror = NULL;   // [Doruk-Aksoy] the line the view clips behind, a mirror's or a line portal's destination
bool g_viewMirrored = false;   // [Doruk-Aksoy] whether that view is a mirror
const void *PortalViewActor() { return NULL; }
void PortalViewVector(float &x, float &y) { x = zx::viewsetup::CurrentView().vectorX; y = zx::viewsetup::CurrentView().vectorY; }
int PortalSpriteIndex() { return g_outerView->NextSpriteIndex(); }
bool PortalRejects(fixed_t x, fixed_t y) { return g_viewMirror != NULL && BehindLine(x, y, g_viewMirror); }
bool PortalMirrors() { return g_viewMirrored; }
int PortalLightCount() { return g_outerView->DynamicLightCount(); }
void PortalViewAngles(float &yaw, float &pitch) { yaw = zx::viewsetup::CurrentView().yaw; pitch = zx::viewsetup::CurrentView().pitch; }
const zx::viewsetup::SpriteViewProvider g_portalView =
{
	PortalViewActor, PortalViewVector, PortalSpriteIndex, PortalRejects, PortalMirrors, PortalLightCount, PortalViewAngles
};

// [Doruk-Aksoy] The portal view's sprite hook, which a wide actor its walk left out is handed to.
void (*g_portalSprite)(const zx::gamecopy::ActorRecord &thing) = NULL;
void PortalWideSprite(int record) { g_portalSprite(*zx::gamecopy::Record(record)); }

// [rc4l] The actors in the sectors the last walk reached, handed to `sprite` inside a portal view, as GL's walk hands them to ProcessSprite.
void PortalSprites(void (*sprite)(const zx::gamecopy::ActorRecord &thing), line_t *clipLine, bool mirrored)
{
	const std::vector<sector_t *> reached(g_sectorOrder);
	g_outerView = &zx::viewsetup::SpriteView();
	g_viewMirror = clipLine;
	g_viewMirrored = mirrored;
	zx::viewsetup::SetSpriteViewProvider(&g_portalView);
	int count;
	const zx::gamecopy::ActorRecord *records = zx::gamecopy::Actors(count);
	// [Doruk-Aksoy] What this view reached, which a wide actor's footprint is judged against.
	zx::modelreach::MarkReached(reached.empty() ? NULL : &reached[0], (int)reached.size());
	for (size_t i = 0; i < reached.size(); i++)
		for (int r = zx::gamecopy::FirstActorIn(reached[i]); r >= 0; r = records[r].nextInSector) sprite(records[r]);
	// [Doruk-Aksoy] And the actors wider than their radius standing in a sector the view never reached, over one it did.
	g_portalSprite = sprite;
	zx::modelreach::EachWideMissed(PortalWideSprite);
	zx::viewsetup::SetSpriteViewProvider(g_outerView);
	g_viewMirror = NULL;
	g_viewMirrored = false;
}

// [Doruk-Aksoy] The skyboxes whose actors this frame's walks have built, by the view each is (PortalViewName), once however many views look into it, since its picture is one.
std::vector<int> g_skyboxActorsBuilt;

// [Doruk-Aksoy] The stacks standing in a skybox (its record), as every walk of it into one picture saw them.
struct SkyboxStacks { int record; std::vector<PortalView> stacks; };
// [Doruk-Aksoy] Those of the player's skyboxes, then those of each reflection being walked, whose own start at g_skyboxStacksFrom.
std::vector<SkyboxStacks> g_skyboxStacks;
size_t g_skyboxStacksFrom = 0;

// [Doruk-Aksoy] What one walk of skybox `record` saw of its stacks, added to what the view's others did, since all look from one eye into one picture.
void KeepSkyboxStacks(int record, const std::vector<PortalView> &seen)
{
	size_t at = g_skyboxStacksFrom;
	while (at < g_skyboxStacks.size() && g_skyboxStacks[at].record != record) at++;
	if (at == g_skyboxStacks.size()) g_skyboxStacks.push_back(SkyboxStacks{ record, {} });
	std::vector<PortalView> &stacks = g_skyboxStacks[at].stacks;
	for (const PortalView &p : seen)
	{
		if (p.stack == NULL) continue;
		const auto kept = std::find_if(stacks.begin(), stacks.end(), [&p](const PortalView &k) { return k.stack == p.stack; });
		if (kept == stacks.end()) { stacks.push_back(p); continue; }
		if (p.slot >= 0) kept->slot = p.slot;
		kept->lines.insert(kept->lines.end(), p.lines.begin(), p.lines.end());
		kept->subs.insert(kept->subs.end(), p.subs.begin(), p.subs.end());
	}
}

// [rc4l] The eye at a skybox's viewpoint where this frame finds it, turned as it has turned, the outer view's put back after.
struct SkyboxEye
{
	explicit SkyboxEye(const zx::gamecopy::ActorRecord &origin, int record)
		: x(viewx), y(viewy), z(viewz), angle(viewangle), sector(viewsector), area(in_area)
	{
		const fixed_t frac = r_ActorFrac;
		viewx = origin.PrevX + FixedMul(frac, origin.x - origin.PrevX);
		viewy = origin.PrevY + FixedMul(frac, origin.y - origin.PrevY);
		viewz = origin.PrevZ + FixedMul(frac, origin.z - origin.PrevZ);
		viewangle += zx::InterpolateAngleBAM(origin.PrevAngle, origin.angle, (int64_t)frac);
		// [rc4l] Not too close to the viewpoint's floor or ceiling, as GL keeps it.
		const fixed_t floorh = origin.Sector->rc.floorplane.ZatPoint(origin.x, origin.y);
		const fixed_t ceilh = origin.Sector->rc.ceilingplane.ZatPoint(origin.x, origin.y);
		if (viewz < floorh + 4 * FRACUNIT) viewz = floorh + 4 * FRACUNIT;
		if (viewz > ceilh - 4 * FRACUNIT) viewz = ceilh - 4 * FRACUNIT;
		g_walkingSkyboxes.push_back(record);
		zx::viewsetup::SetViewArea(record);
	}
	~SkyboxEye()
	{
		g_walkingSkyboxes.pop_back();
		viewx = x; viewy = y; viewz = z;
		viewangle = angle;
		viewsector = sector;
		in_area = area;
	}
	const fixed_t x, y, z;
	const angle_t angle;
	sector_t *const sector;
	const area_t area;
};

// [rc4l] GLSkyboxPortal::DrawContents's walk: from the skybox's eye (SkyboxEye), the clipper opened only where its sky walls were seen from (seenX, seenY), into the skybox walk slot.
// [Doruk-Aksoy] Then its actors to `sprite` from the viewpoint, inside its own map section, for its picture alone, as GL's DrawContents processes its walk's sprites.
// [Doruk-Aksoy] Then each line mirror and line portal standing in it, `depth` being how many portals deep the skybox is; 0 for one the player sees through a stacked view, whose mirrors no pass draws.
void WalkLineViews(const std::vector<PortalView> &seen, const WalkHooks *hooks, long long ex, long long ey, int depth);
void WalkSkybox(const PortalView &p, const WalkHooks *hooks, long long seenX, long long seenY, int depth)
{
	const zx::gamecopy::ActorRecord *const origin = zx::gamecopy::Record(p.skybox);
	if (origin == NULL) return;
	const SkyboxEye eye(*origin, p.skybox);
	const angle_t sa = eye.angle;
	ComputeSeedPortal(g_clip, seenX, seenY, &p.lines[0], int(p.lines.size() / 4), viewangle - sa, viewangle, zx::viewsetup::CurrentView().frustumAngle);
	{
		const MapSectionScope sections;
		MarkMapSectionBit(R_PointInSubsector(viewx, viewy)->mapsection);
		std::vector<PortalView> seen;
		WalkSpec spec = { zx::levelmesh::kSkyboxWalkSlot, zx::levelmesh::kSkyCaptureNone, false, p.skybox, NULL, NULL, NULL };
		const int skyBefore = zx::levelmesh::SkyVerticesHeld(zx::levelmesh::kSkyCaptureSkybox);
		// [Doruk-Aksoy] The view it is, which its stacks and its mirrors stand in.
		const zx::levelmesh::ViewStep step(zx::levelmesh::ComputeSkyboxStep(p.skybox));
		if (depth > 0)
		{
			spec.skyList = zx::levelmesh::kSkyCaptureSkybox;
			spec.portals = &seen;
			spec.lineViews = true;
		}
		spec.portals = &seen;
		WalkShowingStacks(spec, kViewSkybox, p.skybox, depth);
		if (spec.showsStacks) KeepSkyboxStacks(p.skybox, seen);
		const int view = zx::levelmesh::PortalViewName();
		const bool builds = hooks != NULL && hooks->sprite != NULL && std::find(g_skyboxActorsBuilt.begin(), g_skyboxActorsBuilt.end(), view) == g_skyboxActorsBuilt.end();
		if (builds) g_skyboxActorsBuilt.push_back(view);
		if (depth <= 1 && builds)
		{
			const zx::levelmesh::SkyboxCapture capture(p.skybox);
			// [Doruk-Aksoy] Billboarded to the viewpoint's turned view, as the sky picture is drawn.
			zx::viewsetup::TurnView(viewangle);
			PortalSprites(hooks->sprite, NULL, false);
			zx::viewsetup::TurnView(sa);
		}
		if (depth > 0)
		{
			const zx::levelmesh::SceneScope scene;
			zx::levelmesh::NameViewSky(zx::levelmesh::kSkyCaptureSkybox, skyBefore);
			const long long ex = viewx.Raw(), ey = viewy.Raw();
			zx::viewsetup::TurnView(viewangle);
			// [Doruk-Aksoy] Seen in a reflection its actors are built again, turned to that view and kept for its picture.
			if (depth > 1 && builds) PortalSprites(hooks->sprite, NULL, false);
			WalkLineViews(seen, hooks, ex, ey, depth + 1);
			zx::viewsetup::TurnView(sa);
		}
	}
}

// [rc4l] GLSectorStackPortal::DrawContents's walk: from the eye moved by the portal's displacement, over the map sections its subsectors cover, the clipper opened only where its walls were seen from; then its actors to `sprite` from inside the view, and the skyboxes it looks into.
// [Doruk-Aksoy] Seen from (seenX, seenY), `depth` stacked views deep, then each stacked view it shows walked in turn, as GL's portal inside a portal; `mirrors` is how many portals deep the reflection it stands in is, 0 for the player's view, and inSkybox says it stands in a skybox.
void WalkStack(const PortalView &p, const WalkHooks *hooks, long long seenX, long long seenY, int depth, int mirrors = 0, bool inSkybox = false)
{
	FPortal *origin = p.stack;
	const int plane = origin->plane;
	const MapSectionScope sections;
	g_covered.assign(numsubsectors, 0);
	g_coveredList.clear();
	for (size_t i = 0; i < p.subs.size(); i++)
	{
		const FPortalCoverage &cov = p.subs[i]->portalcoverage[plane];
		for (int j = 0; j < cov.sscount; j++)
		{
			const subsector_t *covered = &subsectors[cov.subsectors[j]];
			MarkMapSectionBit(covered->mapsection);
			if (!g_covered[covered - subsectors]) g_coveredList.push_back(int(covered - subsectors));
			g_covered[covered - subsectors] = 1;
		}
	}
	EnsureLevelArrays();
	g_nodeCovered.assign(numnodes, 0);
	if (numnodes > 0 && !g_coveredList.empty()) ComputeNodeCoverage(&g_nodeUp[0], &g_subUp[0], &g_coveredList[0], (int)g_coveredList.size(), &g_nodeCovered[0]);
	ComputeSeedPortal(g_clip, seenX, seenY, &p.lines[0], int(p.lines.size() / 4), 0, viewangle, zx::viewsetup::CurrentView().frustumAngle);
	// [Doruk-Aksoy] A view with room for another below it runs the flats pass afresh, which the player's views already took theirs from.
	const bool nests = p.slot >= 0 && depth < zx::levelmesh::kStackNestLevels;

	const fixed_t sx = viewx, sy = viewy;
	viewx += origin->xDisplacement;
	viewy += origin->yDisplacement;
	// [Doruk-Aksoy] uzdoom@9f9c1eb18a HWSectorStackPortal::Setup: an eye that lands outside what the view covers sees nothing until its subsectors open it, or a wall beside the stack stands in front of it.
	if (numsubsectors > 0 && !g_covered[R_PointInSubsector(viewx, viewy) - subsectors]) g_clip.Block();
	const int list = p.slot >= 0 ? zx::levelmesh::kSkyCaptureStack + p.slot : zx::levelmesh::kSkyCaptureNone;
	if (list != zx::levelmesh::kSkyCaptureNone) zx::levelmesh::BeginViewSky(list);
	std::vector<PortalView> skyboxes;
	const WalkSpec spec = { zx::levelmesh::ComputeStackWalkSlot(p.slot), list, false, -1, &skyboxes, numsubsectors > 0 ? &g_covered[0] : NULL,
		numnodes > 0 ? &g_nodeCovered[0] : NULL, NULL, NULL, nests ? &p : NULL, depth, p.slot >= 0, false, inSkybox };
	WalkOtherView(spec, kViewStack, p.slot, depth);

	// [rc4l] The view's actors, as GL's walk hands them to ProcessSprite, and its decals, captured into the view's slot while its map sections still stand.
	if (hooks != NULL && p.slot >= 0)
	{
		const zx::levelmesh::SceneScope scene;
		const zx::levelmesh::StackWalk walk(p.slot);
		if (hooks->sprite != NULL) PortalSprites(hooks->sprite, NULL, false);
		HandDecals(hooks);
	}
	const long long ex = viewx.Raw(), ey = viewy.Raw();
	// [Doruk-Aksoy] And the mirrors and line portals it shows, itself one of the views they are deep.
	if (p.slot >= 0)
	{
		const zx::levelmesh::ViewStep step(zx::levelmesh::ComputeStackStep(p.slot));
		const zx::levelmesh::SceneScope scene;
		WalkLineViews(skyboxes, hooks, ex, ey, mirrors + 2);
	}
	for (size_t i = skyboxes.size(); i-- > 0; )
		if (!skyboxes[i].lines.empty() && skyboxes[i].skybox >= 0) WalkSkybox(skyboxes[i], hooks, ex, ey, mirrors > 0 ? mirrors + 1 : 0);
	for (size_t i = skyboxes.size(); i-- > 0; )
		if (!skyboxes[i].lines.empty() && skyboxes[i].stack != NULL && skyboxes[i].slot >= 0) WalkStack(skyboxes[i], hooks, ex, ey, depth + 1, mirrors, inSkybox);
	viewx = sx;
	viewy = sy;
}

// [Doruk-Aksoy] The stacks among `seen` walked from the eye now in viewx/viewy, last made first, their actors billboarded to its view.
void WalkStacksSeen(const std::vector<PortalView> &seen, const WalkHooks *hooks, int mirrors, bool inSkybox)
{
	zx::viewsetup::TurnView(viewangle);
	const long long ex = viewx.Raw(), ey = viewy.Raw();
	for (size_t i = seen.size(); i-- > 0; )
		if (!seen[i].lines.empty() && seen[i].stack != NULL && seen[i].slot >= 0) WalkStack(seen[i], hooks, ex, ey, 1, mirrors, inSkybox);
}

// [Doruk-Aksoy] The stacks standing in the skyboxes of the view being walked, `mirrors` portals deep, each from its skybox's eye once every walk of it is done.
void WalkSkyboxStacks(const WalkHooks *hooks, int mirrors)
{
	for (size_t k = g_skyboxStacksFrom; k < g_skyboxStacks.size(); k++)
	{
		const zx::gamecopy::ActorRecord *const origin = zx::gamecopy::Record(g_skyboxStacks[k].record);
		if (origin == NULL) continue;
		const std::vector<PortalView> stacks(g_skyboxStacks[k].stacks);
		const SkyboxEye eye(*origin, g_skyboxStacks[k].record);
		const zx::levelmesh::SceneScope scene;
		const zx::levelmesh::ViewStep step(zx::levelmesh::ComputeSkyboxStep(g_skyboxStacks[k].record));
		WalkStacksSeen(stacks, hooks, mirrors, true);
	}
	g_skyboxStacks.resize(g_skyboxStacksFrom);
	zx::viewsetup::TurnView(viewangle);
}

// [rc4l] The rest of GLMirrorPortal::DrawContents's walk once its eye and clipper stand, nothing behind the mirror walked: its actors to `sprite`, the skyboxes it looks into, and each mirror it shows walked in turn.
// [Doruk-Aksoy] And of HWLineToLinePortal's, `line` then the portal's own, `glass` its destination and `mirror` false; `depth` views deep, `outer` the angle of the view it stands in.
void WalkThroughLine(int line, line_t *glass, bool mirror, const WalkHooks *hooks, int depth, angle_t outer)
{
	std::vector<PortalView> seen;
	WalkSpec spec = { -1, zx::levelmesh::kSkyCaptureMirror, false, -1, &seen, NULL, NULL, glass };
	const int skyBefore = zx::levelmesh::SkyVerticesHeld(zx::levelmesh::kSkyCaptureMirror);
	const size_t outerStacksFrom = g_skyboxStacksFrom;
	g_skyboxStacksFrom = g_skyboxStacks.size();
	const long long ex = viewx.Raw(), ey = viewy.Raw();
	{
		// [Doruk-Aksoy] Named before its walk, whose stacks stand in it.
		const zx::levelmesh::MirrorWalk walk(line, mirror);
		WalkShowingStacks(spec, kViewLine, line, depth);
		const zx::levelmesh::SceneScope scene;
		zx::levelmesh::NameViewSky(zx::levelmesh::kSkyCaptureMirror, skyBefore);
		if (hooks != NULL)
		{
			// [rc4l] Billboarded to the reflected view, as GL's SetupView turns its view vector for the mirror.
			zx::viewsetup::TurnView(viewangle);
			if (hooks->sprite != NULL) PortalSprites(hooks->sprite, glass, mirror);
			HandDecals(hooks);
			zx::viewsetup::TurnView(outer);
		}
		// [rc4l] Each mirror and line portal it shows a view deeper, inside this one's.
		WalkLineViews(seen, hooks, ex, ey, depth + 1);
		// [Doruk-Aksoy] The skybox with the most walls first, whose picture the view starts from, as GL's RenderFirstSkyPortal picks.
		std::stable_sort(seen.begin(), seen.end(), [](const PortalView &a, const PortalView &b) { return a.lines.size() > b.lines.size(); });
		for (size_t i = 0; i < seen.size(); i++)
			if (!seen[i].lines.empty() && seen[i].mirror == NULL && seen[i].lineportal == NULL && seen[i].stack == NULL) WalkSkybox(seen[i], hooks, ex, ey, depth + 1);
		// [Doruk-Aksoy] Then the stacks it shows, and those its skyboxes do.
		WalkStacksSeen(seen, hooks, depth, false);
		WalkSkyboxStacks(hooks, depth);
		zx::viewsetup::TurnView(outer);
	}
	g_skyboxStacksFrom = outerStacksFrom;
}

// [rc4l] GLMirrorPortal::DrawContents's walk, `depth` mirrors deep: from the eye at (eyeX, eyeY) reflected in the line, turned to match, the frustum and the mirror's own span blocked.
void WalkMirror(const PortalView &p, const WalkHooks *hooks, long long eyeX, long long eyeY, int depth)
{
	line_t *line = p.mirror;
	const fixed_t sx = viewx, sy = viewy;
	const angle_t sa = viewangle;
	long long mx, my;
	ComputeMirrorEye(line->v1->x.Raw(), line->v1->y.Raw(), line->v2->x.Raw(), line->v2->y.Raw(), eyeX, eyeY, 1, mx, my);
	viewx = fixed_t::FromRaw(mx);
	viewy = fixed_t::FromRaw(my);
	viewangle = 2 * ComputePointToAnglePrecise(double((line->v2->x - line->v1->x).Raw()), double((line->v2->y - line->v1->y).Raw())) - sa;
	g_clip.Clear();
	const unsigned half = zx::viewsetup::CurrentView().frustumAngle;
	if (half < 0x80000000u) ComputeSeedFrustum(g_clip, viewangle, half);
	g_clip.SafeAddClipRange(ComputePseudoAngle(double((line->v2->x - viewx).Raw()), double((line->v2->y - viewy).Raw())),
		ComputePseudoAngle(double((line->v1->x - viewx).Raw()), double((line->v1->y - viewy).Raw())));
	WalkThroughLine(int(line - lines), line, true, hooks, depth, sa);
	viewx = sx;
	viewy = sy;
	viewangle = sa;
}

// [Doruk-Aksoy] HWLineToLinePortal::Setup's walk, `depth` views deep: from the eye at (eyeX, eyeY) moved through the portal, over the destination's map section, the clipper opened only where its lines were seen.
void WalkLinePortal(const PortalView &p, const WalkHooks *hooks, long long eyeX, long long eyeY, int depth)
{
	line_t *origin = p.lineportal;
	line_t *dest = &lines[origin->rc.portaldest];
	const fixed_t sx = viewx, sy = viewy, sz = viewz;
	const angle_t sa = viewangle;
	const zx::portaltable::PortalMove move = LinePortalMove(origin);
	const zx::portaltable::PortalPose from = { FIXED2DBL(fixed_t::FromRaw(eyeX)), FIXED2DBL(fixed_t::FromRaw(eyeY)), FIXED2DBL(viewz), viewangle };
	const zx::portaltable::PortalPose to = zx::portaltable::ComputePortalEye(move, from);
	viewx = FLOAT2FIXED(to.x);
	viewy = FLOAT2FIXED(to.y);
	viewz = FLOAT2FIXED(to.z);
	viewangle = to.angle;
	const MapSectionScope sections;
	const bool onPolyobj = (dest->sidedef[0]->rc.Flags & WALLF_POLYOBJ) != 0;
	MarkMapSectionBit(onPolyobj ? R_PointInSubsector(dest->v1->rc.x, dest->v1->rc.y)->mapsection : dest->frontsector->subsectors[0]->mapsection);
	MarkMapSectionBit(R_PointInSubsector(viewx, viewy)->mapsection);
	ComputeSeedPortal(g_clip, eyeX, eyeY, &p.lines[0], int(p.lines.size() / 4), move.angleDiff, viewangle, zx::viewsetup::CurrentView().frustumAngle);
	WalkThroughLine(int(origin - lines), dest, false, hooks, depth, sa);
	viewx = sx;
	viewy = sy;
	viewz = sz;
	viewangle = sa;
}

// [Doruk-Aksoy] The mirrors and line portals a view shows, last met first, each `depth` views deep from the eye at (ex, ey), each kind to its own limit (ComputeLineViewDrawn).
void WalkLineViews(const std::vector<PortalView> &seen, const WalkHooks *hooks, long long ex, long long ey, int depth)
{
	for (size_t i = seen.size(); i-- > 0; )
	{
		const bool portal = seen[i].lineportal != NULL;
		if (seen[i].lines.empty() || (!portal && seen[i].mirror == NULL)) continue;
		if (!zx::hwrender::ComputeLineViewDrawn(portal, depth, r_mirror_recursions, r_portal_recursions)) continue;
		if (portal) WalkLinePortal(seen[i], hooks, ex, ey, depth);
		else WalkMirror(seen[i], hooks, ex, ey, depth);
	}
}

} // namespace

zx::portaltable::PortalMove LinePortalMove(const line_t *origin)
{
	const line_t *dest = &lines[origin->rc.portaldest];
	const vertex_t *a = origin->v1, *b = dest->v2;
	const sector_t *fs = origin->frontsector, *ds = dest->frontsector;
	const double dz = zx::portaltable::ComputePortalZShift(origin->rc.portalalign,
		FIXED2DBL(fs->rc.floorplane.ZatPoint(a->rc.x, a->rc.y)), FIXED2DBL(fs->rc.ceilingplane.ZatPoint(a->rc.x, a->rc.y)),
		FIXED2DBL(ds->rc.floorplane.ZatPoint(b->rc.x, b->rc.y)), FIXED2DBL(ds->rc.ceilingplane.ZatPoint(b->rc.x, b->rc.y)));
	return zx::portaltable::ComputePortalMove(LineEnds(origin), LineEnds(dest), false, dz);
}

// [rc4l] A new frame of walks; at the wrap every stamp goes, so an old one cannot read as this frame's.
static void BeginSeen()
{
	EnsureLevelArrays();
	if (++g_seenFrame == 0)
	{
		g_subSeen.Fill(0);
		g_sideSeen.Fill(0);
		g_sectorSeen.Fill(0);
		g_seenFrame = 1;
	}
	g_seenListsReady = false;
	// [Doruk-Aksoy] What a frame noted after its lists were made, or never made them for, is not the next one's.
	g_sideNoted.ComputeTake([](size_t) {});
	g_sectorNoted.ComputeTake([](size_t) {});
}

void WalkView(bool publish, bool derive, const WalkHooks *hooks)
{
	ZX_ZONE("vis/view");   // [Doruk-Aksoy] the player's own walk, whole
	cycle_t clock;
	clock.Reset();
	clock.Clock();
	const WalkSpec spec = { publish ? zx::levelmesh::kMainWalkSlot : -1, derive ? zx::levelmesh::kSkyCaptureMain : zx::levelmesh::kSkyCaptureNone,
		derive, zx::viewsetup::CurrentView().viewRecord, derive ? &g_playerPortals : NULL, NULL, NULL, NULL, hooks != NULL ? hooks->particles : NULL };
	if (publish) zx::levelmesh::BeginSlotVisibility(zx::levelmesh::kMainWalkSlot);
	if (derive)
	{
		BeginSeen();
		g_skyFadeSeen = false;
		zx::levelmesh::BeginViewSky(zx::levelmesh::kSkyCaptureMain);
		zx::levelmesh::BeginPortalViews();
		g_playerPortals.clear();
		g_playerX = viewx.Raw();
		g_playerY = viewy.Raw();
	}
	const unsigned frustum = zx::viewsetup::CurrentView().frustumAngle;
	g_clip.Clear();
	ComputeSeedFrustum(g_clip, viewangle, frustum);
	const int count = WalkSliced(spec, g_playerSlices, 0);
	if (hooks != NULL && hooks->walked != NULL) hooks->walked();
	HandDecals(hooks);
	if (derive)
	{
		const zx::hwrender::SkyFog fog = zx::hwrender::ComputeSkyFog(skyfog, gl_fixedcolormap != CM_DEFAULT, g_skyFadeSeen ? g_skyFade : 0);
		zx::visibility::SetSkyFog(fog.r, fog.g, fog.b, fog.a);
	}
	zx::levelmesh::SetMainVisibility(publish);
	clock.Unclock();
	if (!publish) return;
	g_walkSlices += count;
	g_timedWalks++;
	g_walkMs += clock.TimeMS();
	if (clock.TimeMS() > g_walkMaxMs) g_walkMaxMs = clock.TimeMS();
}

void WalkCameraView(const WalkHooks *hooks)
{
	// [Doruk-Aksoy] Its own lists, or each camera looked again at all the player's last walk and every camera before it reached.
	BeginSeen();
	zx::levelmesh::BeginViewSky(zx::levelmesh::kSkyCaptureCamera);
	// [rc4l] Over the camera's own map section, as RenderViewpoint walks it, not the player's.
	const MapSectionScope sections;
	MarkMapSectionBit(R_PointInSubsector(viewx, viewy)->mapsection);
	g_clip.Clear();
	ComputeSeedFrustum(g_clip, viewangle, zx::viewsetup::CurrentView().frustumAngle);
	const WalkSpec spec = { zx::levelmesh::kCameraWalkSlot, zx::levelmesh::kSkyCaptureCamera, false, zx::viewsetup::CurrentView().viewRecord, NULL, NULL, NULL, NULL,
		hooks != NULL ? hooks->particles : NULL };
	// [Doruk-Aksoy] Its own slot, so its pass draws what it reached rather than the whole level.
	zx::levelmesh::BeginSlotVisibility(zx::levelmesh::kCameraWalkSlot);
	WalkOtherView(spec, kViewCamera, spec.viewRecord, 0);
	zx::levelmesh::SetCameraVisibility(true);
	zx::modelreach::MarkReached(g_sectorOrder.empty() ? NULL : &g_sectorOrder[0], (int)g_sectorOrder.size());
	zx::modelreach::BoundReached(g_sectorOrder.empty() ? NULL : &g_sectorOrder[0], (int)g_sectorOrder.size());
	if (hooks != NULL && hooks->walked != NULL) hooks->walked();
	HandDecals(hooks);
}

void WalkPortalViews(const WalkHooks *hooks)
{
	ZX_ZONE("vis/portal_views");   // [Doruk-Aksoy] every skybox, stack, mirror and line portal seen, walked on this thread
	cycle_t clock;
	clock.Reset();
	clock.Clock();
	// [rc4l] Last made first, as GLPortal::EndFrame pops them; GL renders only a portal with lines.
	const std::vector<PortalView> portals(g_playerPortals);
	g_skyboxActorsBuilt.clear();
	g_skyboxStacks.clear();
	g_skyboxStacksFrom = 0;
	for (size_t i = portals.size(); i-- > 0; )
	{
		if (portals[i].lines.empty()) continue;
		if (portals[i].stack != NULL) WalkStack(portals[i], hooks, g_playerX, g_playerY, 1);
		else if (portals[i].mirror != NULL)
		{
			zx::levelmesh::AddWalkedMirror(int(portals[i].mirror - lines));
			WalkMirror(portals[i], hooks, g_playerX, g_playerY, 1);
		}
		else if (portals[i].lineportal != NULL)
		{
			zx::levelmesh::AddWalkedMirror(int(portals[i].lineportal - lines));
			WalkLinePortal(portals[i], hooks, g_playerX, g_playerY, 1);
		}
		else WalkSkybox(portals[i], hooks, g_playerX, g_playerY, 1);
	}
	WalkSkyboxStacks(hooks, 0);
	clock.Unclock();
	g_portalWalkMs += clock.TimeMS();
}

// [rc4l] The seen sectors and sidedefs as lists, in index order, once a frame.
static void MakeSeenLists()
{
	if (g_seenListsReady) return;
	g_seenListsReady = true;
	g_seenSectors.clear();
	g_seenSides.clear();
	g_sectorNoted.ComputeTake([](size_t i) { g_seenSectors.push_back((int)i); });
	g_sideNoted.ComputeTake([](size_t i) { g_seenSides.push_back((int)i); });
}

const int *SectorsWalkedThisFrame(int &count)
{
	MakeSeenLists();
	count = (int)g_seenSectors.size();
	return count ? &g_seenSectors[0] : NULL;
}

const int *SidesWalkedThisFrame(int &count)
{
	MakeSeenLists();
	count = (int)g_seenSides.size();
	return count ? &g_seenSides[0] : NULL;
}

void ForgetWalk()
{
	g_subSeen.Clear();
	g_sideSeen.Clear();
	g_sectorSeen.Clear();
	g_seenSides.clear();
	g_seenSectors.clear();
	g_seenListsReady = false;
	g_sectorOrder.clear();
	g_segEnds.clear();
	g_walkNodes.clear();
	g_sideNoted.Clear();
	g_sectorNoted.Clear();
	g_slices.clear();
	g_subSector.clear();
	g_transferSectors.clear();
	g_nodeUp.clear();
	g_subUp.clear();
	g_lastTransfer = NULL;
	g_ranks.Clear();
	g_rankDerived.Clear();
	g_rankSub.Clear();
	g_subState.Clear();
	g_lineFirst.Clear();
	g_sectorWalked.clear();
	g_polyWalks.clear();
	for (int k = 0; k < 6; k++) g_arraysFor[k] = -1;
	g_playerPortals.clear();
	g_coverageNodes.clear();
}

}} // namespace zx::visibility

DIAG_ONLY_CCMD( fua_vis_report )
{
	const int walks = zx::visibility::g_timedWalks;
	Printf( "player walks: %d, mean %.3f ms (max %.3f), portal views %.3f ms a frame\n", walks,
		walks ? zx::visibility::g_walkMs / walks : 0.0, zx::visibility::g_walkMaxMs, walks ? zx::visibility::g_portalWalkMs / walks : 0.0 );
	if (walks) Printf( "  clipping %.3f ms a frame over every walk, the player's in %.1f slices, %d clipped again for a height transfer\n",
		zx::visibility::g_clipMs / walks, double(zx::visibility::g_walkSlices) / walks, zx::visibility::g_transferReruns );
	zx::visibility::g_transferReruns = 0;
	zx::visibility::g_clipMs = 0;
	zx::visibility::g_walkSlices = 0;
	if (walks) Printf( "  a frame's walks reach %lld subsectors and %lld segs, %lld facing the eye, %lld past the clipper\n",
		zx::visibility::g_walkSubs / walks, zx::visibility::g_walkSegs / walks, zx::visibility::g_walkFacing / walks, zx::visibility::g_walkOpen / walks );
	zx::visibility::g_walkSubs = zx::visibility::g_walkSegs = zx::visibility::g_walkFacing = zx::visibility::g_walkOpen = 0;
	// [Doruk-Aksoy] And each other view walked since the last report, by what it is, which one and how many views deep.
	static const char *const kinds[] = { "camera", "stack", "skybox", "line" };
	for (auto &at : zx::visibility::g_viewSlices)
	{
		zx::visibility::ViewSlices &v = at.second;
		if (v.walks > 0) Printf( "  %s %d, %d deep: %d walks, %.3f ms each in %.1f slices, the slowest %.3f ms of %.3f, %lld segs\n", kinds[at.first >> 48], (int)(unsigned)at.first, (int)(at.first >> 32 & 0xffff),
			v.walks, v.ms / v.walks, double(v.slices) / v.walks, v.slowestMs / v.walks, v.sliceMs / v.walks, v.tried );
		v.walks = v.slices = 0;
		v.ms = v.slowestMs = v.sliceMs = 0;
	}
	zx::visibility::g_timedWalks = 0;
	zx::visibility::g_walkMs = zx::visibility::g_walkMaxMs = zx::visibility::g_portalWalkMs = 0;
}
