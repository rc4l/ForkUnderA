// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/gamecopy/gamecopy.h"
#include "features/gamecopy/actors.h"
#include "features/gamecopy/players.h"
#include "features/gamecopy/xfloors.h"
#include "features/gamecopy/lights.h"
#include "features/actor-layout/actorprefetch.h"   // [Doruk-Aksoy] the lines TakeActor reads, fetched ahead
#include "features/fine-chase/fly.h"   // [Doruk-Aksoy] LeanDrawn
#include "features/smooth-steps/smoothsteps.h"
#include "features/sticky/sticky.h"   // [MGOOOOOO] ViewerAlpha, for one stuck to the view's body
#include "features/decorate-uzdoom/spritelook.h"   // [Kaori-Chani] ShownStartsOf
#include "features/gamecopy/level.h"
#include "features/gamecopy/particles.h"
#include "features/gamecopy/decals.h"
#include "features/gamecopy/seen.h"
#include "features/gamecopy/polyobjs.h"
#include "features/gamecopy/scanpool.h"   // [Doruk-Aksoy] the game thread's own pool at a tic's end
#include "features/postprocess/postprocess.h"   // [Doruk-Aksoy] SetDrawnShaders
#include "features/models/models.h"   // [Doruk-Aksoy] ActorModelReach
#include "features/change-model/changemodel.h"   // [Doruk-Aksoy] FindFrame, a weapon's HUD model under A_ChangeModel
#include "features/modelreach/computation/modelreach_compute.h"   // [Doruk-Aksoy] an actor's reach at its scale
#include "features/sprites/computation/spriteframe_compute.h"   // [Doruk-Aksoy] ComputeViewHider
#include "features/viewsetup/computation/viewsetup_compute.h"   // [rc4l] kTorchPower, kLightAmpPower
#include "features/gamecopy/computation/recordlinks_compute.h"
#include "features/gamecopy/computation/actorchains_compute.h"   // [Doruk-Aksoy] sector links from the walk of the actor list
#include "features/gamecopy/computation/elementindex_compute.h"   // [Doruk-Aksoy] ComputeIndexIn, a sector pointer's index by address
#include "features/gamecopy/computation/filldue_compute.h"
#include "features/gamecopy/computation/serial_compute.h"
#include "features/reverse-gravity/reversegravity.h"   // [MGOOOOOO] HalfTurned
#include "features/gamecopy/computation/indexruns_compute.h"   // [Doruk-Aksoy] the sky boxes the tic's end took, looked up once a run
#include "features/gamecopy/computation/prescan_compute.h"
#include "features/gamecopy/computation/framepose_compute.h"   // [Doruk-Aksoy] a frame's pose of a record
#include "features/gamecopy/computation/changelog_compute.h"
#include "features/gamecopy/computation/linereshape_compute.h"
#include "features/gamecopy/computation/thinkerorder_compute.h"   // [Doruk-Aksoy] the thinker lists' arrays
#include "features/handoff/effects.h"   // [rc4l] EffectsRun, Deferring
#include "features/gamecopy/actorlists.h"
#include "features/gamecopy/tintsubject.h"
#include "features/frame/computation/oracle_compute.h"
#include "features/net-snapshot/ghostactor.h"   // [Kaori-Chani] GhostFrame, MirrorPlayerNum, GhostsOn
#include "features/net-snapshot/computation/flags_compute.h"   // [MGOOOOOO] SNAPFW_FLAGS
#include "features/actormaterials/actormaterials.h"   // [Doruk-Aksoy] StartMaterial, ComputeMirrorMaterial
#include "features/handoff/seam.h"
#include "features/portals/portals.h"   // [Doruk-Aksoy] P_GetDefaultSkybox
#include "features/gamecopy/portalactors.h"   // [Doruk-Aksoy] actors standing across a portal
#include "features/portals/linkedgroups.h"   // [Doruk-Aksoy] R_TakePortalGroups
#include "features/telemetry/telemetry.h"

#include "c_cvars.h"
#include "c_dispatch.h"
#include "doomstat.h"
#include "network.h"
#include "features/net-session/netrole.h"
#include "features/net-client/netclient.h"   // [rc4l] the server packets a client applied, which change its world between tics
#include "d_player.h"
#include "doomtype.h"
#include "a_pickups.h"
#include "a_artifacts.h"
#include "g_shared/a_sharedglobal.h"
#include "r_utility.h"
#include "v_palette.h"
#include "features/jobs/jobs.h"   // [rc4l] the change scans split across the pool
#include "features/jobs/computation/joinparts_compute.h"   // [Doruk-Aksoy] the actor list gathered by chunks
#include "features/jobs/computation/runstart_compute.h"   // [Doruk-Aksoy] the moving planes shared by whole sectors
#include "g_level.h"
#include "g_game.h"   // [rc4l] GAME_GetEndLevelDelay
#include "cl_demo.h"   // [rc4l] CLIENTDEMO_IsInFreeSpectateMode
#include "p_local.h"
#include "p_trace.h"
#include "po_man.h"
#include "r_defs.h"
#include "r_state.h"
#include "r_data/r_interpolate.h"
#include "r_sky.h"
#include "r_data/r_translate.h"
#include "textures/textures.h"

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#if defined(_MSC_VER) && (defined(_M_X64) || defined(_M_IX86))
#include <xmmintrin.h>   // [Doruk-Aksoy] _mm_prefetch
#endif
#include <type_traits>
#include <unordered_map>
#include <vector>

// [rc4l] Holds the render copy to the live game while tics run inline: before each frame's views, and after each view's interpolations.
CVAR(Bool, fua_copy_check, false, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)
// [rc4l] Holds each fill to the whole-map scan that the tic's end scan or a client's change logs spared it, counting what they missed, for fuactl fixture prescancheck and the netplay scenarios.
CVAR(Bool, fua_copy_prescan_check, false, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)
// [Doruk-Aksoy] Takes the actor records on the thread that ran the tic, at its end, so the handoff only swaps them in; 0 takes them in the handoff as before.
CVAR(Bool, fua_dev_copy_pretake, true, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)
// [Doruk-Aksoy] "Class x y": every record of that class posed at that map point on each drawn frame through the frame pose, for the framepose scenario.
CVAR(String, fua_dev_pose, "", CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)

namespace zx { namespace gamecopy {

unsigned int g_actorLists = 0;
unsigned int g_thinkerLists = 0;
bool g_clientTicsThreaded = false;   // [Doruk-Aksoy] whether a client's tics run on the game thread, parsing packets only at a tic's start or take-back

void SetClientTicsThreaded(bool on)
{
	g_clientTicsThreaded = on;
}

// [Doruk-Aksoy] Whether the sectors, sides and lines, or the actors too, may change between a tic's end scan and its fill.
static bool MapScanUntrusted()
{
	return ComputeMapScanUntrusted(zx::net::InClientMode(), g_clientTicsThreaded);
}

static bool ActorScanUntrusted()
{
	return ComputeActorScanUntrusted(zx::net::InClientMode(), g_clientTicsThreaded, zx::netsnapshot::GhostsOn());
}

namespace {

// [rc4l] What a change to a member means to the renderer's caches.
enum { kShape = 1, kPlacement = 2, kLook = 4 };

Blends g_blends;      // [rc4l] what frames blend, from the last fill
FillStamp g_filled;   // [rc4l] the tic and server packets the copy was last taken at, tic -1 for none this level
bool g_levelLoaded = false;   // [rc4l] whether a level is set up for the copy to read, from InitLevel until ForgetLevel
Blends g_gathering;   // [rc4l] what the interpolations add while a fill gathers
zx::frame::OracleTally g_before, g_after;

// [rc4l] Each member type compared by its value, never by the padding beside it.
bool Same(const zx::Fixed &a, const zx::Fixed &b) { return a.Raw() == b.Raw(); }
template <class T> typename std::enable_if<std::is_integral<T>::value || std::is_pointer<T>::value, bool>::type Same(T a, T b) { return a == b; }
bool Same(float a, float b) { return memcmp(&a, &b, sizeof(float)) == 0; }
bool Same(FTextureID a, FTextureID b) { return a == b; }
template <class T, class TT> bool Same(const TFlags<T, TT> &a, const TFlags<T, TT> &b) { return a.GetValue() == b.GetValue(); }
bool Same(const FRenderStyle &a, const FRenderStyle &b) { return a.AsDWORD == b.AsDWORD; }
bool Same(const pspdef_t &a, const pspdef_t &b)
{
	return a.state == b.state && a.tics == b.tics && Same(a.sx, b.sx) && Same(a.sy, b.sy) && a.sprite == b.sprite && a.frame == b.frame &&
		a.processPending == b.processPending && a.layer == b.layer && a.Flags == b.Flags && Same(a.alpha, b.alpha) && Same(a.RenderStyle, b.RenderStyle) &&
		Same(a.scalex, b.scalex) && Same(a.scaley, b.scaley) && Same(a.oldx, b.oldx) && Same(a.oldy, b.oldy) && a.bInterpolate == b.bInterpolate;
}
template <class T> bool Same(const std::vector<T> &a, const std::vector<T> &b)
{
	if (a.size() != b.size()) return false;
	for (size_t i = 0; i < a.size(); i++) if (!Same(a[i], b[i])) return false;
	return true;
}
bool Same(const FWeaponBobIn &a, const FWeaponBobIn &b)
{
	return a.spectating == b.spectating && a.weapon == b.weapon && a.bobStyle == b.bobStyle && Same(a.bobSpeed, b.bobSpeed) && Same(a.bobRangeX, b.bobRangeX) &&
		Same(a.bobRangeY, b.bobRangeY) && Same(a.stillBobRange, b.stillBobRange) && Same(a.stillBobSpeed, b.stillBobSpeed) && Same(a.viewSwaySpeed, b.viewSwaySpeed) &&
		Same(a.motionSwaySpeed, b.motionSwaySpeed) && Same(a.jumpSwaySpeed, b.jumpSwaySpeed) && a.swayStyle == b.swayStyle && a.viewPitchStyle == b.viewPitchStyle &&
		Same(a.viewPitchOffset, b.viewPitchOffset) && a.levelTime == b.levelTime && a.bobbing == b.bobbing && Same(a.bob, b.bob) && Same(a.viewBob, b.viewBob) && a.swayRunning == b.swayRunning &&
		Same(a.angleDelta, b.angleDelta) && Same(a.pitchDelta, b.pitchDelta) && Same(a.jumpVelz, b.jumpVelz) && Same(a.velz, b.velz) && Same(a.z, b.z) &&
		Same(a.prevZ, b.prevZ) && Same(a.pitch, b.pitch) && a.onground == b.onground && a.jumpTics == b.jumpTics && Same(a.crouchViewDelta, b.crouchViewDelta);
}
bool Same(const ScreenBlendLayers &a, const ScreenBlendLayers &b)
{
	if (a.applies != b.applies || !Same(a.cap, b.cap) || a.layers.size() != b.layers.size()) return false;
	for (size_t i = 0; i < a.layers.size(); i++)
		if (!Same(a.layers[i].r, b.layers[i].r) || !Same(a.layers[i].g, b.layers[i].g) || !Same(a.layers[i].b, b.layers[i].b) || !Same(a.layers[i].a, b.layers[i].a)) return false;
	return true;
}
bool Same(const FTransform &a, const FTransform &b)
{
	return Same(a.xoffs, b.xoffs) && Same(a.yoffs, b.yoffs) && Same(a.xscale, b.xscale) && Same(a.yscale, b.yscale) && Same(a.angle, b.angle) &&
		Same(a.base_angle, b.base_angle) && Same(a.base_yoffs, b.base_yoffs);
}
bool Same(const secplane_core_t &a, const secplane_core_t &b)
{
	return Same(a.a, b.a) && Same(a.b, b.b) && Same(a.c, b.c) && Same(a.d, b.d) && Same(a.ic, b.ic);
}
bool Same(const side_part_t &a, const side_part_t &b)
{
	return Same(a.xoffset, b.xoffset) && Same(a.yoffset, b.yoffset) && Same(a.xscale, b.xscale) && Same(a.yscale, b.yscale) && Same(a.texture, b.texture);
}
template <class T, size_t N> bool Same(const T (&a)[N], const T (&b)[N])
{
	for (size_t i = 0; i < N; i++) if (!Same(a[i], b[i])) return false;
	return true;
}

// [rc4l] A plane's texture moving is placement, anything else about it reshapes the walls round it.
int ChangePlane(const sector_splane_t (&rc)[2], const sector_splane_t (&live)[2])
{
	int change = 0;
	for (int i = 0; i < 2; i++)
	{
		if (!Same(rc[i].xform, live[i].xform)) change |= kPlacement;
		if (!Same(rc[i].Flags, live[i].Flags) || !Same(rc[i].Light, live[i].Light) || !Same(rc[i].alpha, live[i].alpha) ||
			!Same(rc[i].Texture, live[i].Texture) || !Same(rc[i].TexZ, live[i].TexZ) ||
			// [Doruk-Aksoy] features/sector-glow: a plane's own glow lights the walls round it.
			!Same(rc[i].GlowColor, live[i].GlowColor) || !Same(rc[i].GlowHeight, live[i].GlowHeight)) change |= kShape;
	}
	return change;
}
template <class R, class L> int ChangeShape(const R &rc, const L &live) { return Same(rc, live) ? 0 : kShape; }
template <class R, class L> int ChangeLook(const R &rc, const L &live) { return Same(rc, live) ? 0 : (kLook | kShape); }

template <class R, class L> void Take(R &rc, const L &live) { rc = live; }
template <class T, size_t N> void Take(T (&rc)[N], const T (&live)[N]) { for (size_t i = 0; i < N; i++) Take(rc[i], live[i]); }

// [rc4l] Every listed member holds the type the live structure's does (a plane its core), so the list cannot name a member the copy lacks.
#define ZX_COPY_FIELD(kind, member, group) ZX_TYPECHECK_##kind(member)
#define ZX_TYPECHECK_sector(m) static_assert(std::is_convertible<const decltype(sector_t::m) &, const decltype(SectorState::m) &>::value || std::is_same<decltype(sector_t::m), decltype(SectorState::m)>::value, "sector " #m);
#define ZX_TYPECHECK_side(m) static_assert(std::is_same<decltype(side_t::m), decltype(SideState::m)>::value, "side " #m);
#define ZX_TYPECHECK_line(m) static_assert(std::is_same<decltype(line_t::m), decltype(LineState::m)>::value, "line " #m);
#define ZX_TYPECHECK_vertex(m) static_assert(std::is_same<decltype(vertex_t::m), decltype(VertexState::m)>::value, "vertex " #m);
#include "features/gamecopy/fields.h"
#undef ZX_COPY_FIELD
#undef ZX_TYPECHECK_sector
#undef ZX_TYPECHECK_side
#undef ZX_TYPECHECK_line
#undef ZX_TYPECHECK_vertex

// [rc4l] The list names every member of each state: the same members in the same order make a struct of the same size.
#define ZX_COPY_FIELD(kind, member, group) ZX_LISTED_##kind(member)
#define ZX_LISTED_sector(m) decltype(SectorState::m) m;
#define ZX_LISTED_side(m)
#define ZX_LISTED_line(m)
#define ZX_LISTED_vertex(m)
struct SectorListed {
#include "features/gamecopy/fields.h"
};
#undef ZX_LISTED_sector
#undef ZX_LISTED_side
#define ZX_LISTED_sector(m)
#define ZX_LISTED_side(m) decltype(SideState::m) m;
struct SideListed {
#include "features/gamecopy/fields.h"
};
#undef ZX_LISTED_side
#undef ZX_LISTED_line
#define ZX_LISTED_side(m)
#define ZX_LISTED_line(m) decltype(LineState::m) m;
struct LineListed {
#include "features/gamecopy/fields.h"
};
#undef ZX_LISTED_line
#undef ZX_LISTED_vertex
#define ZX_LISTED_line(m)
#define ZX_LISTED_vertex(m) decltype(VertexState::m) m;
struct VertexListed {
#include "features/gamecopy/fields.h"
};
#undef ZX_COPY_FIELD
#undef ZX_LISTED_sector
#undef ZX_LISTED_side
#undef ZX_LISTED_line
#undef ZX_LISTED_vertex
static_assert(sizeof(SectorListed) == sizeof(SectorState), "fields.h and SectorState list different members");
static_assert(sizeof(SideListed) == sizeof(SideState), "fields.h and SideState list different members");
static_assert(sizeof(LineListed) == sizeof(LineState), "fields.h and LineState list different members");
static_assert(sizeof(VertexListed) == sizeof(VertexState), "fields.h and VertexState list different members");

// [rc4l] How a live structure differs from a state it was taken in: its copy, or the scan's record of the copy as last taken.
int SectorChangeFrom(const SectorState &c, const sector_t &s)
{
	int change = 0;
#define ZX_COPY_FIELD(kind, member, group) ZX_CHANGE_##kind(member, group)
#define ZX_CHANGE_sector(m, g) change |= Change##g(c.m, s.m);
#define ZX_CHANGE_side(m, g)
#define ZX_CHANGE_line(m, g)
#define ZX_CHANGE_vertex(m, g)
#include "features/gamecopy/fields.h"
#undef ZX_CHANGE_sector
#undef ZX_CHANGE_side
#define ZX_CHANGE_sector(m, g)
#define ZX_CHANGE_side(m, g) change |= Change##g(c.m, d.m);
	return change;
}

int SideChangeFrom(const SideState &c, const side_t &d)
{
	int change = 0;
#include "features/gamecopy/fields.h"
	return change;
}
#undef ZX_CHANGE_side
#undef ZX_CHANGE_line
#define ZX_CHANGE_side(m, g)
#define ZX_CHANGE_line(m, g) change |= Change##g(c.m, l.m);

int LineChangeFrom(const LineState &c, const line_t &l)
{
	int change = 0;
#include "features/gamecopy/fields.h"
	return change;
}
#undef ZX_CHANGE_line
#undef ZX_CHANGE_vertex
#define ZX_CHANGE_line(m, g)
#define ZX_CHANGE_vertex(m, g) change |= Change##g(v.rc.m, v.m);

int VertexChange(const vertex_t &v)
{
	int change = 0;
#include "features/gamecopy/fields.h"
	return change;
}

int SectorChange(const sector_t &s) { return SectorChangeFrom(s.rc, s); }
int SideChange(const side_t &d) { return SideChangeFrom(d.rc, d); }
int LineChange(const line_t &l) { return LineChangeFrom(l.rc, l); }
#undef ZX_COPY_FIELD
#undef ZX_CHANGE_sector
#undef ZX_CHANGE_side
#undef ZX_CHANGE_line
#undef ZX_CHANGE_vertex

// [rc4l] The first member a structure's copy holds differently, for fua_copy_report.
#define ZX_COPY_FIELD(kind, member, group) ZX_DIFFER_##kind(member, group)
#define ZX_DIFFER_sector(m, g) if (Change##g(s.rc.m, s.m)) return #m;
#define ZX_DIFFER_side(m, g)
#define ZX_DIFFER_line(m, g)
#define ZX_DIFFER_vertex(m, g)
const char *SectorDiffers(const sector_t &s)
{
#include "features/gamecopy/fields.h"
	return NULL;
}
#undef ZX_DIFFER_sector
#undef ZX_DIFFER_side
#define ZX_DIFFER_sector(m, g)
#define ZX_DIFFER_side(m, g) if (Change##g(d.rc.m, d.m)) return #m;
const char *SideDiffers(const side_t &d)
{
#include "features/gamecopy/fields.h"
	return NULL;
}
#undef ZX_DIFFER_side
#undef ZX_DIFFER_line
#define ZX_DIFFER_side(m, g)
#define ZX_DIFFER_line(m, g) if (Change##g(l.rc.m, l.m)) return #m;
const char *LineDiffers(const line_t &l)
{
#include "features/gamecopy/fields.h"
	return NULL;
}
#undef ZX_COPY_FIELD
#undef ZX_DIFFER_sector
#undef ZX_DIFFER_side
#undef ZX_DIFFER_line
#undef ZX_DIFFER_vertex

#define ZX_COPY_FIELD(kind, member, group) ZX_TAKE_##kind(member)
#define ZX_TAKE_sector(m) Take(s.rc.m, s.m);
#define ZX_TAKE_side(m)
#define ZX_TAKE_line(m)
#define ZX_TAKE_vertex(m)
void TakeSector(sector_t &s)
{
#include "features/gamecopy/fields.h"
}
#undef ZX_TAKE_sector
#undef ZX_TAKE_side
#define ZX_TAKE_sector(m)
#define ZX_TAKE_side(m) Take(d.rc.m, d.m);
void TakeSide(side_t &d)
{
#include "features/gamecopy/fields.h"
}
#undef ZX_TAKE_side
#undef ZX_TAKE_line
#define ZX_TAKE_side(m)
#define ZX_TAKE_line(m) Take(l.rc.m, l.m);
void TakeLine(line_t &l)
{
#include "features/gamecopy/fields.h"
}
#undef ZX_TAKE_line
#undef ZX_TAKE_vertex
#define ZX_TAKE_line(m)
#define ZX_TAKE_vertex(m) Take(v.rc.m, v.m);
void TakeVertex(vertex_t &v)
{
#include "features/gamecopy/fields.h"
}
#undef ZX_COPY_FIELD
#undef ZX_TAKE_sector
#undef ZX_TAKE_side
#undef ZX_TAKE_line
#undef ZX_TAKE_vertex

// [Doruk-Aksoy] Counts every change of a sector's planes in the copy, which any lane may make.
std::atomic<unsigned> g_planeSerial{ 1 };

void Bump(sector_t &s, int change)
{
	if (change & kShape) { s.rcShape++; g_planeSerial.fetch_add(1, std::memory_order_relaxed); }
	if (change & kPlacement) s.rcPlacement++;
	if (change & kLook) s.rcLook++;
}

// [rc4l] Items each pool lane compares at a time.
// [Doruk-Aksoy] Few enough that Sunder MAP11's 3,544 sectors make a chunk for every lane of the game thread's pool.
static const int kScanChunk = 512;

// [rc4l] Each of count items' change worked out across the job pool, since on Sunder MAP16 the sector and side scans alone were 2.4 ms of a tic's handoff; it only reads, so the copy is taken afterwards on this thread.
template <class Change> static void ScanChanges(int count, std::vector<int> &out, Change change)
{
	out.resize(count > 0 ? count : 0);
	auto scan = [&](int lo, int hi, int) { for (int i = lo; i < hi; i++) out[i] = change(i); };
	ScanPool().ParallelChunks(count, kScanChunk, scan);
}

// [rc4l] The map as the copy last took it, which a scan beside the frames compares against, since the frames blend the copy itself.
std::vector<SectorState> g_sectorTaken;
std::vector<SideState> g_sideTaken;
std::vector<LineState> g_lineTaken;

// [Doruk-Aksoy] One kind of map item noted where it changes: those changed since the last fill, which a tic's end compares instead of all of them.
struct NotedKind
{
	ChangeLog log;
	int slice = 0;       // [Doruk-Aksoy] where the next slice compared whole starts
	int untracked = 0;   // [Doruk-Aksoy] the items the last listing's slice found changed with no note
};
NotedKind g_sectorsNoted, g_sidesNoted, g_linesNoted;
unsigned g_notes = 0;   // [Doruk-Aksoy] how many changes were noted, an item noted twice counted twice
// [Doruk-Aksoy] Items of each kind compared whole at each listing besides those noted, so a write nobody noted is still taken within a few seconds and counted.
const int kVerifySlice = 1024;

// [Doruk-Aksoy] Every kind's log to be compared whole, over the level's items when one is loaded and none when not.
static void ResetNoted(bool loaded)
{
	ComputeLogReset(g_sectorsNoted.log, loaded ? numsectors : 0, true);
	ComputeLogReset(g_sidesNoted.log, loaded ? numsides : 0, true);
	ComputeLogReset(g_linesNoted.log, loaded ? numlines : 0, true);
	g_sectorsNoted.slice = g_sidesNoted.slice = g_linesNoted.slice = 0;
}

// [Doruk-Aksoy] A kind's log empty over count items, once every change up to now is taken.
static void RestartNoted(NotedKind &k, int count)
{
	if (k.log.noted.size() != (size_t)count) ComputeLogReset(k.log, count, false);
	else ComputeLogClear(k.log);
}

// [rc4l] Every item's state as the copy holds it now kept for the next scan, as a level starts.
void KeepAllTaken()
{
	g_sectorTaken.resize(numsectors);
	g_sideTaken.resize(numsides);
	g_lineTaken.resize(numlines);
	for (int i = 0; i < numsectors; i++) g_sectorTaken[i] = sectors[i].rc;
	for (int i = 0; i < numsides; i++) g_sideTaken[i] = sides[i].rc;
	for (int i = 0; i < numlines; i++) g_lineTaken[i] = lines[i].rc;
}

// [rc4l] What the last tic changed of the map, found as it ended, and when.
struct Prescan
{
	PrescanStamp stamp;
	std::vector<int> sectors, sides, lines;
};
Prescan g_prescan;
unsigned g_fills = 0;   // [rc4l] fills since the start, which a scan is stamped with
const std::vector<int> kNoneScanned;

// [Doruk-Aksoy] The indices of count items that changed, each chunk listing its own across the scanning thread's pool, joined in order.
template <class Changed> static void ListChanges(int count, std::vector<int> &out, Changed changed)
{
	zx::jobs::JobPool &pool = ScanPool();
	const int chunk = zx::jobs::ComputeChunkFor(count, kScanChunk, pool.Workers());
	static std::vector<zx::jobs::Part<int>> parts;
	zx::jobs::ComputeEmptyParts(parts, zx::jobs::ComputeChunkCount(count, chunk));
	auto list = [&](int lo, int hi, int)
	{
		std::vector<int> &into = parts[lo / chunk].items;
		for (int i = lo; i < hi; i++) if (changed(i)) into.push_back(i);
	};
	pool.ParallelChunks(count, chunk, list);
	static std::vector<int> starts;
	zx::jobs::ComputeJoinParts(parts, out, starts);
}

// [Doruk-Aksoy] The sectors fills took since the backend's sector light table last read them, which on a client read every sector every frame.
ChangeLog g_sectorsTaken;

// [rc4l] Sector i taken if it changed, and the state its copy is in now kept for the next scan; true when taken.
// [Doruk-Aksoy] From any lane, as it writes that sector's copy alone; the caller notes those taken for the backend (g_sectorsTaken).
bool FillSector(int i, int change)
{
	if (change != 0) { TakeSector(sectors[i]); Bump(sectors[i], change); }
	g_sectorTaken[i] = sectors[i].rc;
	return change != 0;
}

bool FillSide(int i, int change)
{
	if (change != 0) { TakeSide(sides[i]); sides[i].rcShape++; }
	g_sideTaken[i] = sides[i].rc;
	return change != 0;
}

// [Doruk-Aksoy] The line flags the wall bake reads.
const unsigned kWallLineFlags = ML_TWOSIDED | ML_3DMIDTEX | ML_ADDTRANS | ML_DONTPEGTOP | ML_DONTPEGBOTTOM | ML_WRAP_MIDTEX | ML_CLIP_MIDTEX;

template <class L> LineWallLook WallLookOf(const L &l)
{
	return { l.Alpha.Raw(), l.special, (unsigned)l.flags & kWallLineFlags };
}

bool FillLine(int i, int change)
{
	if (change != 0)
	{
		line_t &l = lines[i];
		// [Doruk-Aksoy] Its sides marked changed, as only their own changes rebaked the walls drawn from them.
		if (ComputeLineReshapesWalls(WallLookOf(l.rc), WallLookOf(l)))
			for (side_t *sd : l.sidedef) if (sd != NULL) sd->rcShape++;
		TakeLine(l);
	}
	g_lineTaken[i] = lines[i].rc;
	return change != 0;
}

// [Doruk-Aksoy] The items of one kind that changed taken, of the candidates alone when they were listed and else of all count, the candidates' kept states refreshed either way since a blended copy can match the game untaken; taken gets those taken.
// [Doruk-Aksoy] onLanes says fill may run on any lane, each item by one.
const int kFillChunk = 64;   // [Doruk-Aksoy] candidates a lane takes at a time
template <class Change, class Fill> static void FillChanged(int count, const std::vector<int> &candidates, bool listed, Change change, Fill fill, std::vector<int> &taken, bool onLanes)
{
	taken.clear();
	if (listed && onLanes)
	{
		// [Doruk-Aksoy] Every candidate is listed once, so each lane takes its own; one by one Ar Luminae's moving sectors took 0.23 ms of a tic.
		static std::vector<zx::jobs::Part<int>> parts;
		static std::vector<int> starts;
		const int candidateCount = (int)candidates.size(), chunk = zx::jobs::ComputeChunkFor(candidateCount, kFillChunk, zx::jobs::Pool().Workers());
		zx::jobs::ComputeEmptyParts(parts, zx::jobs::ComputeChunkCount(candidateCount, chunk));
		auto take = [&](int lo, int hi, int)
		{
			std::vector<int> &into = parts[lo / chunk].items;
			for (int k = lo; k < hi; k++) if (fill(candidates[k], change(candidates[k]))) into.push_back(candidates[k]);
		};
		zx::jobs::Pool().ParallelChunks(candidateCount, chunk, take);
		zx::jobs::ComputeJoinParts(parts, taken, starts);
		return;
	}
	if (listed)
	{
		for (int i : candidates) if (fill(i, change(i))) taken.push_back(i);
		return;
	}
	static std::vector<int> changes;
	ScanChanges(count, changes, change);
	for (int i = 0; i < count; i++) if (changes[i] != 0 && fill(i, changes[i])) taken.push_back(i);
	for (int i : candidates) fill(i, 0);
}

// [rc4l] Only a polyobject's vertices move; one that moved reshapes the polyobject's every side.
void FillPolyobjects()
{
	for (int p = 0; p < po_NumPolyobjs; p++)
	{
		FPolyObj &po = polyobjs[p];
		bool moved = false;
		for (unsigned i = 0; i < po.Vertices.Size(); i++)
		{
			vertex_t &v = *po.Vertices[i];
			if (VertexChange(v) == 0) continue;
			TakeVertex(v);
			moved = true;
		}
		if (moved) for (unsigned i = 0; i < po.Sidedefs.Size(); i++) po.Sidedefs[i]->rcShape++;
	}
}

// [Doruk-Aksoy] A set of actor records with what frames read beside them, so the game thread can take the next tic's while frames read the last's.
struct RecordSet
{
	std::vector<ActorRecord> actors;
	std::vector<ActorCullPoint> cullPoints;
	std::vector<int> wide;   // [Doruk-Aksoy] the records whose model reaches past their radius, in record order
	std::vector<int> reaching;   // [Doruk-Aksoy] the records whose model reaches at all, in record order
	std::vector<int> nearPlanes;   // [Doruk-Aksoy] the records that may stand across a linked plane (MayCrossPlane)
	std::vector<zx::jobs::Part<int>> wideParts, reachingParts, planeParts;   // [Doruk-Aksoy] and each chunk's share of them as the take found them
	std::vector<int> partStarts;   // [Doruk-Aksoy] where each chunk's share begins once joined
};

RecordSet g_records;   // [Doruk-Aksoy] the records frames read
std::vector<ActorRecord> &g_actors = g_records.actors;   // [rc4l] the last fill's actors, reused fill to fill
std::vector<ActorCullPoint> &g_cullPoints = g_records.cullPoints;   // [Doruk-Aksoy] g_actors' frustum test inputs, one a record
std::vector<int> &g_wide = g_records.wide;
std::vector<int> g_firstIn;          // [rc4l] each sector's first record
std::vector<int> g_skyBoxes;         // [rc4l] each sector's floor and ceiling sky viewpoint records
std::vector<int> g_slotSkyBoxes;     // [Doruk-Aksoy] each sector portal slot's skybox record for the walls copying it, -1 the plain sky
std::vector<unsigned> g_planeSlots;   // [Doruk-Aksoy] each sector's floor and ceiling portal slots, taken with its sky viewpoints
std::vector<PortalHorizon> g_slotHorizons;   // [Doruk-Aksoy] each sector portal slot as an EE plane or horizon portal
int g_defaultSkyBox = -1;
std::vector<const AActor *> g_skyViewpoints;   // [Doruk-Aksoy] each sector's floor and ceiling sky viewpoints, kept until the sector is noted
std::vector<KeyRun<const AActor *>> g_skyRuns;   // [Doruk-Aksoy] the runs of sectors sharing one, and whether any has changed since they were made
bool g_skyRunsStale = true;
const AActor *g_defaultViewpoint = NULL;   // [Doruk-Aksoy] the level's default one they were looked up under
unsigned int g_lastSerial = kNoId;   // [rc4l] the last id given
std::unordered_map<unsigned int, int> g_byId;   // [rc4l] each id's record, built by the first lookup after a fill
bool g_byIdBuilt = false;
int g_level = 0;   // [rc4l] which level the copy is of

// [rc4l] Actors each pool lane takes at a time.
static const int kActorChunk = 256;

// [Doruk-Aksoy] What the walk of the actor list notes of each actor's sector chain, its head and next, by its place.
struct ActorChains
{
	std::vector<int> head;
	std::vector<AActor *> next;
};

// [Doruk-Aksoy] Where the sector chain an actor is in starts and what follows it there, as LinkChains reads them.
uintptr_t FirstChainHead() { return numsectors > 0 ? reinterpret_cast<uintptr_t>(&sectors[0].thinglist) : 0; }
void NoteChain(const AActor *a, uintptr_t firstHead, int &head, AActor *&next)
{
	head = ComputeChainHead(reinterpret_cast<uintptr_t>(a->sprev), firstHead, sizeof(sector_t), numsectors);
	next = a->snext;
}

// [Doruk-Aksoy] Each thinker list as an array in its order (DThinker::Thinkers[i] bucket i, FreshThinkers[i] bucket kFreshBucket + i), kept by FThinkerList::AddTail and DThinker::Remove.
OrderBuckets g_order;
const int kFreshBucket = MAX_STATNUM + 2;

// [Doruk-Aksoy] A hint to start loading the cache line at p, which never faults, so a pointer to anything is safe to give it.
inline void Prefetch(const void *p)
{
#if defined(_MSC_VER) && (defined(_M_X64) || defined(_M_IX86))
	_mm_prefetch(static_cast<const char *>(p), _MM_HINT_T0);
#elif defined(__GNUC__) || defined(__clang__)
	__builtin_prefetch(p);
#else
	(void)p;
#endif
}

// [Doruk-Aksoy] Actors ahead the render copy's take fetches, each one's lines overlapping the take of those before it.
const int kCopyAhead = 4;

// [Doruk-Aksoy] Slots ahead an array's actors are fetched, as many as their loads can overlap.
const size_t kFetchAhead = 16;

// [Doruk-Aksoy] Each actor in slots [lo, hi) of a thinker list's array, each one's class, links and ids fetched slots ahead, which a walk down the lists' links cannot do.
template <class Visit> void VisitSlots(const std::vector<void *> &items, int lo, int hi, Visit visit)
{
	for (int k = lo; k < hi; k++)
	{
		if (k + (int)kFetchAhead < hi && items[k + kFetchAhead] != NULL)
		{
			const AActor *const ahead = static_cast<const AActor *>(items[k + kFetchAhead]);
			Prefetch(ahead);
			Prefetch(&ahead->snext);
			Prefetch(&ahead->rcSerial);
		}
		void *const item = items[k];
		if (item != NULL && static_cast<DThinker *>(item)->IsKindOf(RUNTIME_CLASS(AActor))) visit(static_cast<AActor *>(item));
	}
}

// [Doruk-Aksoy] The buckets holding actors in TThinkerIterator<AActor>'s order: the thinking statnums, each one's list then its fresh list.
// [Kaori-Chani] features/net-snapshot parks a mirror in STAT_INFO, which does not think, so
// its bucket comes last: an actor there is drawn without any record's order shifting.
const std::vector<int> &ActorBuckets()
{
	static std::vector<int> buckets;
	if (buckets.empty())
	{
		for (int stat = STAT_FIRST_THINKING; stat <= MAX_STATNUM; stat++)
		{
			buckets.push_back(stat);
			buckets.push_back(kFreshBucket + stat);
		}
		buckets.push_back(STAT_INFO);
		buckets.push_back(kFreshBucket + STAT_INFO);
	}
	return buckets;
}

// [Doruk-Aksoy] Each actor the thinker lists hold, in TThinkerIterator<AActor>'s order, read from their arrays.
template <class Visit> void ForEachMirroredActor(Visit visit)
{
	for (const int bucket : ActorBuckets())
		if (bucket < (int)g_order.items.size()) VisitSlots(g_order.items[bucket], 0, (int)g_order.items[bucket].size(), visit);
}

// [Doruk-Aksoy] The arrays closed up where more has left than stays, each moved thinker told its slot.
void CompactMirror()
{
	for (int b = 0; b < (int)g_order.items.size(); b++)
		if (ComputeOrderSparse(g_order, b)) ComputeOrderCompact(g_order, b, [](void *item, int slot) { static_cast<DThinker *>(item)->rcOrderSlot = slot; });
}

// [Doruk-Aksoy] Every actor in thinker order walked down the lists themselves, which fua_copy_prescan_check holds the arrays to.
// [Kaori-Chani] Walked by statnum in ActorBuckets' order rather than by one iterator over
// them all, since STAT_INFO is 0 and would otherwise come first here and last there.
void WalkActors(std::vector<AActor *> &out)
{
	out.clear();
	for (int stat = STAT_FIRST_THINKING; stat <= MAX_STATNUM; stat++)
	{
		TThinkerIterator<AActor> it(stat);
		for (AActor *a; (a = it.Next()) != NULL; ) out.push_back(a);
	}
	TThinkerIterator<AActor> info(STAT_INFO);
	for (AActor *a; (a = info.Next()) != NULL; ) out.push_back(a);
}

// [rc4l] Every actor in thinker order, each given its id in that order, as the records will hold them.
// [Doruk-Aksoy] Gathered by chunks of the thinker arrays across the scanning thread's pool, since each actor is three cold lines, then joined in order; the few with no id get theirs after, in order.
void ListActors(std::vector<AActor *> &out, ActorChains &chains)
{
	const uintptr_t firstHead = FirstChainHead();
	CompactMirror();
	static std::vector<OrderChunk> chunks;
	ComputeOrderChunks(g_order, ActorBuckets(), kActorChunk, chunks);
	zx::jobs::JobPool &pool = ScanPool();
	// [Doruk-Aksoy] A part a chunk, or one part of every chunk on a pool of no workers, whose places need no moving after.
	const int n = (int)chunks.size();
	const int group = zx::jobs::ComputeChunkFor(n, 1, pool.Workers());
	const int groups = zx::jobs::ComputeChunkCount(n, group);
	static std::vector<zx::jobs::Part<AActor *>> parts, nexts;
	static std::vector<zx::jobs::Part<int>> heads, unnamed;
	zx::jobs::ComputeEmptyParts(parts, groups);
	zx::jobs::ComputeEmptyParts(nexts, groups);
	zx::jobs::ComputeEmptyParts(heads, groups);
	zx::jobs::ComputeEmptyParts(unnamed, groups);
	auto gather = [firstHead, group](int lo, int hi, int)
	{
		const int g = lo / group;
		for (int c = lo; c < hi; c++)
			VisitSlots(g_order.items[chunks[c].bucket], chunks[c].lo, chunks[c].hi, [firstHead, g](AActor *a)
			{
				// [rc4l] Its place noted while it is in cache, which LinkListed reads; a pass of its own cost a Complex Doom fight half a millisecond a tic.
				std::vector<AActor *> &listed = parts[g].items;
				a->rcListed = (int)listed.size();
				if (a->rcSerial == kNoId) unnamed[g].items.push_back((int)listed.size());
				listed.push_back(a);
				// [Doruk-Aksoy] Its chain noted here too, which spares LinkChains a walk of every sector's chain, a millisecond of a DnD fight's tic.
				heads[g].items.emplace_back();
				nexts[g].items.emplace_back();
				NoteChain(a, firstHead, heads[g].items.back(), nexts[g].items.back());
			});
	};
	pool.ParallelChunks(n, group, gather);
	static std::vector<int> starts;
	zx::jobs::ComputeJoinParts(parts, out, starts);
	zx::jobs::ComputeJoinParts(heads, chains.head, starts);
	zx::jobs::ComputeJoinParts(nexts, chains.next, starts);
	// [Doruk-Aksoy] Each place in its part moved to its place in the list, across the pool while those actors are still in cache.
	auto place = [](int g, int) { if (starts[g] != 0) for (AActor *a : parts[g].items) a->rcListed += starts[g]; };
	if (groups > 1) pool.ParallelFor(groups, place);
	for (int g = 0; g < groups; g++)
		for (const int k : unnamed[g].items) parts[g].items[k]->rcSerial = g_lastSerial = ComputeNextSerial(g_lastSerial);
}

// [Doruk-Aksoy] Each actor of a list kept from the last fill has its chain read again, across the pool, since its actors only moved; walking the thinkers for it took 0.57 ms of each of a DnD client's fills.
void NoteChains(const std::vector<AActor *> &list, ActorChains &chains)
{
	const int count = (int)list.size();
	chains.head.resize(count);
	chains.next.resize(count);
	const uintptr_t firstHead = FirstChainHead();
	auto note = [&](int lo, int hi, int) { for (int i = lo; i < hi; i++) NoteChain(list[i], firstHead, chains.head[i], chains.next[i]); };
	zx::jobs::Pool().ParallelChunks(count, kActorChunk, note);
}

// [rc4l] Each sector's actors linked by their places in list, in its thinglist's order: its first in firstIn, each one's next in next; list is ListActors', whose places each actor holds.
void LinkListed(const std::vector<AActor *> &list, std::vector<int> &firstIn, std::vector<int> &next)
{
	firstIn.resize(numsectors);
	next.assign(list.size(), -1);
	RecordLinks links;
	for (int s = 0; s < numsectors; s++)
	{
		links.Begin(firstIn[s]);
		for (AActor *a = sectors[s].thinglist; a != NULL; a = a->snext)
		{
			const int r = a->rcListed;
			if (ComputeHoldsRecord(r, (int)list.size()) && list[r] == a) links.Add(r, next[r]);
		}
	}
}

// [Doruk-Aksoy] Each sector's actors linked as LinkListed links them, from the chains the walk of list noted, or by LinkListed when a chain's head was not listed.
void LinkChains(const std::vector<AActor *> &list, const ActorChains &chains, std::vector<int> &firstIn, std::vector<int> &next)
{
	const int count = (int)list.size();
	const auto placeOf = [&list, count](AActor *a) { const int r = a->rcListed; return ComputeHoldsRecord(r, count) && list[r] == a ? r : -1; };
	// [Doruk-Aksoy] Linked by chunks across the scanning thread's pool, since each next's place is a line the listing's lanes just wrote on other cores.
	zx::jobs::JobPool &pool = ScanPool();
	const int chunk = zx::jobs::ComputeChunkFor(count, kActorChunk, pool.Workers());
	static std::vector<RangeCount> counts;
	counts.assign(zx::jobs::ComputeChunkCount(count, chunk), RangeCount());
	ComputeChainLinksBegin(chains.head.size(), numsectors, firstIn, next);
	auto link = [&](int lo, int hi, int)
	{
		ComputeChainLinksIn(lo, hi, chains.head, chains.next, numsectors, placeOf, [](AActor *a) { return a->snext; }, firstIn, next, counts[lo / chunk].value);
	};
	pool.ParallelChunks(count, chunk, link);
	if (!ComputeChainLinksWhole(counts)) LinkListed(list, firstIn, next);
}

std::vector<AActor *> g_listed;                    // [rc4l] the actors as the tic ended, in thinker order
std::vector<int> g_listedFirstIn, g_listedNext;   // [rc4l] and each sector's list of them

std::vector<AActor *> g_held;   // [Doruk-Aksoy] the actors the last fill took, in thinker order
std::vector<int> g_heldNext;    // [Doruk-Aksoy] and each one's next in its sector
ActorListStamp g_heldMade;      // [Doruk-Aksoy] and when that list was made

// [Doruk-Aksoy] The actor list as it stands now: this level, after this many thinker list changes.
ActorListStamp ListStampNow()
{
	ActorListStamp s;
	s.made = true;
	s.level = g_level;
	s.thinkerLists = g_thinkerLists;
	return s;
}

// [Doruk-Aksoy] A record's frustum test inputs, from where it stands now.
ActorCullPoint CullPointOf(const ActorRecord &record)
{
	return ComputeActorCullPoint(record.Sector != NULL, FIXED2FLOAT(record.x), FIXED2FLOAT(record.y), FIXED2FLOAT(record.z), FIXED2FLOAT(record.height),
		FIXED2FLOAT(record.radius), record.modelReach);
}

// [Doruk-Aksoy] One record and its cull point from its live actor, its sector link kept.
void TakeRecord(AActor &live, int next, ActorRecord &record, ActorCullPoint &cull)
{
	TakeActor(live, record);
	record.nextInSector = next;
	cull = CullPointOf(record);
}

bool RecordIsWide(const ActorRecord &r)
{
	return r.Sector != NULL && zx::modelreach::ComputeReachIsWide(r.modelFootprint, FIXED2FLOAT(r.radius));
}

// [Doruk-Aksoy] Which of a set's lists a record belongs in.
struct RecordKinds
{
	explicit RecordKinds(const ActorRecord &r)
		: wide(RecordIsWide(r)), reaching(zx::modelreach::ComputeReachIsSome(r.modelReach)), nearPlane(MayCrossPlane(r))
	{
	}
	bool operator!=(const RecordKinds &o) const { return wide != o.wide || reaching != o.reaching || nearPlane != o.nearPlane; }
	void List(int i, std::vector<int> &wides, std::vector<int> &reachings, std::vector<int> &nearPlanes) const
	{
		if (wide) wides.push_back(i);
		if (reaching) reachings.push_back(i);
		if (nearPlane) nearPlanes.push_back(i);
	}
	bool wide, reaching, nearPlane;
};

// [Doruk-Aksoy] The lists made again from scratch, for a retake that changed any.
void RelistRecords(RecordSet &set)
{
	set.wide.clear();
	set.reaching.clear();
	set.nearPlanes.clear();
	for (int i = 0; i < (int)set.actors.size(); i++)
		RecordKinds(set.actors[i]).List(i, set.wide, set.reaching, set.nearPlanes);
}

// [rc4l] Taken across the pool, each lane writing only its own actors and records, since Sunder MAP11's 6,029 took 0.9 ms of a browser's handoff.
// [Doruk-Aksoy] Each live actor told its record only when noteRecord, since frames read that beside a take on the game thread.
void TakeRecords(const std::vector<AActor *> &list, const std::vector<int> &next, RecordSet &out, zx::jobs::JobPool &pool, bool noteRecord)
{
	out.actors.resize(list.size());
	out.cullPoints.resize(list.size());
	// [Doruk-Aksoy] Each chunk notes its wide and reaching actors while their records are at hand, where a pass over the records afterwards took 0.09 ms of Sunder MAP11's fill.
	const int chunks = zx::jobs::ComputeChunkCount((int)list.size(), kActorChunk);
	zx::jobs::ComputeEmptyParts(out.wideParts, chunks);
	zx::jobs::ComputeEmptyParts(out.reachingParts, chunks);
	zx::jobs::ComputeEmptyParts(out.planeParts, chunks);
	auto take = [&list, &next, &out, noteRecord](int lo, int hi, int) {
		std::vector<int> &wide = out.wideParts[lo / kActorChunk].items;
		std::vector<int> &reaching = out.reachingParts[lo / kActorChunk].items;
		std::vector<int> &nearPlanes = out.planeParts[lo / kActorChunk].items;
		const size_t fetch = zx::actorlayout::CopyBytes();
		for (int i = lo; i < hi; i++)
		{
			// [Doruk-Aksoy] features/actor-layout: the lines TakeActor reads, a few actors ahead.
			if (i + kCopyAhead < hi) zx::actorlayout::PrefetchLines(list[i + kCopyAhead], fetch);
			if (noteRecord) list[i]->rcRecord = i;
			TakeRecord(*list[i], next[i], out.actors[i], out.cullPoints[i]);
			RecordKinds(out.actors[i]).List(i, wide, reaching, nearPlanes);
		}
	};
	pool.ParallelChunks((int)list.size(), kActorChunk, take);
	zx::jobs::ComputeJoinParts(out.wideParts, out.wide, out.partStarts);
	zx::jobs::ComputeJoinParts(out.reachingParts, out.reaching, out.partStarts);
	zx::jobs::ComputeJoinParts(out.planeParts, out.nearPlanes, out.partStarts);
}

RecordSet g_preTaken;  // [Doruk-Aksoy] the records the game thread took at its tic's end, which the handoff swaps in
bool g_preTakenFresh = false;   // [Doruk-Aksoy] whether g_preTaken holds the tic's end list's records
bool g_lastFillPreTaken = false;   // [Doruk-Aksoy] whether the last fill swapped them in, which fua_copy_prescan_check then holds to the game
const void *g_preCamera = NULL; // [Doruk-Aksoy] the console player's camera and cheats those records were taken under
int g_preCheats = 0;

void PreTakeActors()
{
	g_preTakenFresh = false;
	if (!fua_dev_copy_pretake) return;
	ZX_ZONE("copy/pretake");
	TakeRecords(g_listed, g_listedNext, g_preTaken, ScanPool(), false);
	// [Doruk-Aksoy] The lights too, which the same fills swap in, since their ids come from the actor list just made.
	PreTakeLights();
	// [Doruk-Aksoy] And the floor and ceiling marks, which the same fills take from here.
	{ ZX_ZONE("copy/pretake_marks"); PreTakeFlatDecals(); }
	g_preCamera = players[consoleplayer].camera;
	g_preCheats = players[consoleplayer].cheats;
	g_preTakenFresh = true;
}

// [Doruk-Aksoy] Each player's medal icon taken again, the one actor the main thread's half of a tic changes between the tic's end and the handoff.
void RetakeIcons()
{
	bool listsChanged = false;
	for (int p = 0; p < MAXPLAYERS; p++)
	{
		if (!playeringame[p] || players[p].pIcon == NULL) continue;
		AActor *const icon = players[p].pIcon;
		const int r = icon->rcRecord;
		if (!ComputeHoldsRecord(r, (int)g_records.actors.size()) || g_records.actors[r].who != icon) continue;
		const RecordKinds was(g_records.actors[r]);
		TakeRecord(*icon, g_records.actors[r].nextInSector, g_records.actors[r], g_records.cullPoints[r]);
		listsChanged |= was != RecordKinds(g_records.actors[r]);
	}
	if (listsChanged) RelistRecords(g_records);
}

int g_extraRecords = 0;   // [Doruk-Aksoy] how many records at the end of the last fill came from the extra source, which no live actor holds
int (*g_extraCount)() = NULL;
bool (*g_extraTake)(int, ActorRecord &) = NULL;

// [Doruk-Aksoy] A record after the actors', first in its sector's list; `wide` when one whose sprite passes its radius is to be drawn from every sector it covers, as an actor is, which pooled effects aren't.
void AppendExtra(const ActorRecord &record, bool wide)
{
	const int index = (int)g_records.actors.size();
	const int sector = int(record.Sector - sectors);
	g_records.actors.push_back(record);
	g_records.actors.back().nextInSector = g_firstIn[sector];
	g_firstIn[sector] = index;
	RecordKinds kinds(record);
	kinds.wide &= wide;
	kinds.List(index, g_records.wide, g_records.reaching, g_records.nearPlanes);
	g_records.cullPoints.push_back(CullPointOf(record));
	g_extraRecords++;
}

// [Doruk-Aksoy] The extra source's records, then those standing across a portal once more on its far side, the source's among them.
void AppendExtraActors()
{
	g_extraRecords = 0;
	R_TakePortalGroups();
	const int count = g_extraCount != NULL ? g_extraCount() : 0;
	ActorRecord record;
	for (int i = 0; i < count; i++)
		if (g_extraTake(i, record) && record.Sector != NULL) AppendExtra(record, false);
	for (const ActorRecord &across : ActorsAcrossPortals(g_records.nearPlanes)) AppendExtra(across, true);
}

// [rc4l] Every actor in thinker order, then each sector's records linked in its thinglist's order, the list and links the tic's end made when they still hold (listed).
// [Doruk-Aksoy] Or the list the last fill held, its chains read again, when no thinker joined or left a list since (kept); a listed fill swaps in the records the tic's end took when they still hold.
void FillActors(bool listed, bool kept)
{
	ZX_ZONE("copy/actor_fill");   // [rc4l] the actor records taken
	g_byIdBuilt = false;
	const bool preTaken = ComputePreTakeUsable(g_preTakenFresh, listed, g_preCamera, players[consoleplayer].camera, g_preCheats, players[consoleplayer].cheats);
	g_preTakenFresh = false;
	if (listed)
	{
		g_held.swap(g_listed);
		g_heldNext.swap(g_listedNext);
		g_firstIn.swap(g_listedFirstIn);
	}
	else
	{
		static ActorChains chains;
		if (kept) { ZX_ZONE("copy/actor_chains"); NoteChains(g_held, chains); }
		else { ZX_ZONE("copy/actor_list"); ListActors(g_held, chains); }
		{ ZX_ZONE("copy/actor_link"); LinkChains(g_held, chains, g_firstIn, g_heldNext); }
	}
	ZX_COUNT("copy/actor_list_kept", "fills", kept ? 1 : 0);
	ZX_COUNT("copy/pretaken", "fills", preTaken ? 1 : 0);
	g_lastFillPreTaken = preTaken;
	g_heldMade = ListStampNow();
	// [rc4l] The camera's read barrier settled before the lanes read it, since one finding it destroyed clears it.
	AActor *const camera = players[consoleplayer].camera;
	(void)camera;
	if (preTaken)
	{
		ZX_ZONE("copy/pretake_swap");
		std::swap(g_records, g_preTaken);
		auto note = [](int lo, int hi, int) { for (int i = lo; i < hi; i++) g_held[i]->rcRecord = i; };
		zx::jobs::Pool().ParallelChunks((int)g_held.size(), kActorChunk, note);
		RetakeIcons();
	}
	else
	{
		ZX_ZONE("copy/actor_take");
		TakeRecords(g_held, g_heldNext, g_records, zx::jobs::Pool(), true);
	}
	AppendExtraActors();
	ZX_COUNT("copy/actors", "actors", g_records.actors.size());
}

int RecordIndexOf(const AActor *a);

// [Doruk-Aksoy] Sector i's sky viewpoints looked up again.
void TakeSkyViewpoints(int i)
{
	for (int pos = 0; pos < 2; pos++)
	{
		const AActor *const sky = sectors[i].GetSkyBox(pos);
		if (g_skyViewpoints[i * 2 + pos] != sky) { g_skyViewpoints[i * 2 + pos] = sky; g_skyRunsStale = true; }
		g_planeSlots[i * 2 + pos] = sectors[i].Portals[pos];
	}
}

// [Doruk-Aksoy] Every sector portal slot as an EE plane or horizon portal.
void TakeSlotHorizons()
{
	g_slotHorizons.resize(sectorPortals.Size());
	for (unsigned i = 0; i < sectorPortals.Size(); i++)
	{
		const int origin = (int)ComputeIndexIn(sectorPortals[i].mOrigin, sectors, numsectors);
		g_slotHorizons[i].kind = zx::portaltable::ComputePortalHorizonKind(sectorPortals[i].mType, origin);
		g_slotHorizons[i].origin = origin;
	}
}

// [rc4l] Each sector's sky viewpoints and the level's default one, as records.
// [Doruk-Aksoy] The viewpoints looked up again only of the sectors noted since the last fill and those it took, every write of one noting its sector, and of all when the default moved, where reading every sector was up to half a millisecond of a tic.
void FillSkyBoxes(const std::vector<int> &sectorsTaken)
{
	const AActor *const standard = P_GetDefaultSkybox();
	const bool whole = g_sectorsNoted.log.whole || g_skyViewpoints.size() != (size_t)numsectors * 2 || standard != g_defaultViewpoint;
	g_skyViewpoints.resize((size_t)numsectors * 2);
	g_planeSlots.resize(g_skyViewpoints.size());
	if (whole) for (int i = 0; i < numsectors; i++) TakeSkyViewpoints(i);
	else
	{
		for (int i : g_sectorsNoted.log.list) TakeSkyViewpoints(i);
		for (int i : sectorsTaken) TakeSkyViewpoints(i);
	}
	g_defaultViewpoint = standard;
	// [Doruk-Aksoy] Each run of sectors sharing one looked up once, and written only where its record moved.
	g_skyBoxes.resize(g_skyViewpoints.size());
	if (whole || g_skyRunsStale) ComputeKeyRuns(g_skyViewpoints.data(), (int)g_skyViewpoints.size(), g_skyRuns);
	g_skyRunsStale = false;
	ComputeRunIndices(g_skyRuns, (int)g_skyBoxes.size(), RecordIndexOf, g_skyBoxes.data());
	g_defaultSkyBox = RecordIndexOf(standard);
	// [Doruk-Aksoy] Every portal slot's skybox for the walls copying it, the table being a handful of slots.
	g_slotSkyBoxes.resize(sectorPortals.Size());
	for (unsigned i = 0; i < sectorPortals.Size(); i++)
		g_slotSkyBoxes[i] = zx::portaltable::ComputeCopiedWallSkybox(sectorPortals[i].mType, RecordIndexOf(sectorPortals[i].mSkybox));
	TakeSlotHorizons();
}

// [rc4l] The first member two records hold differently, or NULL.
const char *ActorDiffers(const ActorRecord &a, const ActorRecord &b)
{
#define ZX_ACTOR_FIELD(m) if (!Same(a.m, b.m)) return #m;
#define ZX_ACTOR_DERIVED(type, m) if (!Same(a.m, b.m)) return #m;
#include "features/gamecopy/fields.h"
#undef ZX_ACTOR_FIELD
#undef ZX_ACTOR_DERIVED
	return NULL;
}

const char *PlayerDiffers(const PlayerRecord &a, const PlayerRecord &b)
{
#define ZX_PLAYER_FIELD(m) if (!Same(a.m, b.m)) return #m;
#define ZX_PLAYER_DERIVED(type, m) if (!Same(a.m, b.m)) return #m;
#include "features/gamecopy/fields.h"
#undef ZX_PLAYER_FIELD
#undef ZX_PLAYER_DERIVED
	return NULL;
}

LevelRecord g_level_;   // [rc4l] the level as the last fill took it
zx::postprocess::ShaderTable g_levelShaders;   // [Doruk-Aksoy] the level's post-process shader state the last fill took
zx::actormaterials::InstanceTable g_levelActorMaterials;   // [Doruk-Aksoy] the actors' own fua_Material values the last fill took
zx::viewfog::FogTable g_levelViewFog;   // [Doruk-Aksoy] the view fogs the last fill took
int g_viewFogCentre = -1;   // [Doruk-Aksoy] the record the console player's fog is centred on
AActor *(*g_viewFogCentreSource)(int player) = NULL;   // [Doruk-Aksoy] features/view-fog's centre lookup, which it installs

void TakeLevel(LevelRecord &out)
{
#define ZX_LEVEL_FIELD(m) out.m = level.m;
#include "features/gamecopy/fields.h"
#undef ZX_LEVEL_FIELD
	out.sky1 = sky1texture;
	out.sky2 = sky2texture;
	out.endLevelDelay = GAME_GetEndLevelDelay () != 0;
	out.freeSpectate = CLIENTDEMO_IsInFreeSpectateMode ();
	if (g_levelShaders.generation != level.fua_postShaders.generation) g_levelShaders = level.fua_postShaders;
	if (g_levelActorMaterials.generation != level.fua_actorMaterials.generation) g_levelActorMaterials = level.fua_actorMaterials;
	if (g_levelViewFog.generation != level.fua_viewFog.generation) g_levelViewFog = level.fua_viewFog;
}

const char *LevelDiffers(const LevelRecord &a, const LevelRecord &b)
{
#define ZX_LEVEL_FIELD(m) if (!Same(a.m, b.m)) return #m;
#define ZX_LEVEL_DERIVED(type, m) if (!Same(a.m, b.m)) return #m;
#include "features/gamecopy/fields.h"
#undef ZX_LEVEL_FIELD
#undef ZX_LEVEL_DERIVED
	return NULL;
}

PlayerRecord g_players[MAXPLAYERS];   // [rc4l] the last fill's players
bool g_inGame[MAXPLAYERS];
std::vector<ViewSource> g_sources;    // [rc4l] the last fill's view sources
std::vector<CameraTexture> g_cameras;  // [rc4l] the last fill's camera textures

// [rc4l] The index of a live actor's record in this fill, -1 for none.
int RecordIndexOf(const AActor *a)
{
	return a != NULL && ComputeHoldsRecord(a->rcRecord, (int)g_actors.size()) && g_actors[a->rcRecord].who == a ? a->rcRecord : -1;
}

void AddLayer(void *layers, float r, float g, float b, float a)
{
	const BlendLayer l = { r, g, b, a };
	static_cast<std::vector<BlendLayer> *>(layers)->push_back(l);
}

void TakePlayer(player_t &live, PlayerRecord &out)
{
#define ZX_PLAYER_FIELD(m) out.m = live.m;
#include "features/gamecopy/fields.h"
#undef ZX_PLAYER_FIELD
	out.who = &live;
	out.number = int(&live - players);
	out.mo = RecordIndexOf(live.mo);
	AActor *const camera = live.camera;
	out.camera = camera != NULL ? RecordIndexOf(camera) : out.mo;
	out.lightPower = zx::viewsetup::kNoLightPower;
	if (live.mo != NULL)
		for (AInventory *inv = live.mo->Inventory; inv; inv = inv->Inventory)
		{
			if (inv->IsKindOf(RUNTIME_CLASS(APowerTorch))) out.lightPower = zx::viewsetup::kTorchPower;
			else if (inv->IsKindOf(RUNTIME_CLASS(APowerLightAmp))) out.lightPower = zx::viewsetup::kLightAmpPower;
		}
	out.hasWeapon = live.ReadyWeapon != NULL;
	out.weaponFOVScale = live.ReadyWeapon != NULL ? live.ReadyWeapon->FOVScale : 0.f;
	out.weaponType = live.ReadyWeapon != NULL ? live.ReadyWeapon->GetClass() : NULL;
	out.weaponYAdjust = live.ReadyWeapon != NULL ? live.ReadyWeapon->YAdjust : fixed_t(0);
	// [rc4l] Find, not operator[], which would make the layer it looks for.
	const pspdef_t *const weaponLayer = live.psprites.Find(ps_weapon);
	out.weaponModels = live.ReadyWeapon != NULL ? live.ReadyWeapon->Ext().ChangedModels : NULL;
	out.hudModel = live.ReadyWeapon != NULL && weaponLayer != NULL && weaponLayer->state != NULL &&
		zx::changemodel::FindFrame(out.weaponModels, live.ReadyWeapon->GetClass(), weaponLayer->state->sprite, weaponLayer->state->GetFrame(), false) != NULL;
	out.bobIn = P_WeaponBobInputs(&live);
	out.layers.clear();
	for (unsigned i = 0; i < live.psprites.Size(); i++) out.layers.push_back(live.psprites.Element(i));
	out.screenBlend.layers.clear();
	out.screenBlend.cap = 0.f;
	out.screenBlend.applies = V_PlayerBlendLayers(&live, 0.5f, 175, AddLayer, &out.screenBlend.layers, out.screenBlend.cap);
}

// [rc4l] A player naming no camera sees through its body, which D_Display also writes back, so the copy only reads.
void FillPlayers()
{
	for (int i = 0; i < MAXPLAYERS; i++)
	{
		g_inGame[i] = playeringame[i];
		if (g_inGame[i]) TakePlayer(players[i], g_players[i]);
	}
}

ViewSource TakeViewSource(int record, AActor *actor)
{
	ViewSource v;
	v.record = record;
	DEarthquake::StaticGetQuakes(actor, v.quakes);
	v.chaseX = v.chaseY = v.chaseZ = 0;
	v.chaseSector = NULL;
	v.chaseTurn = 0;
	v.chasePortal = NULL;
	memset(&v.weaponVis, 0, sizeof(v.weaponVis));
	v.chased = (players[consoleplayer].cheats & CF_CHASECAM) || actor->health <= 0;
	if (v.chased)
	{
		FTraceResults way;
		P_AimCamera(actor, v.chaseX, v.chaseY, v.chaseZ, v.chaseSector, way);
		v.chaseTurn = way.PortalTurn;
		v.chasePortal = way.Portal;
	}
	v.unrestricted = P_IsSpectatorUnrestricted(actor);
	// [rc4l] The weapon's style starts from the actor's own and its inventory alters it.
	v.weaponVis.RenderStyle = actor->RenderStyle;
	v.weaponVis.alpha = actor->alpha;
	v.weaponVis.colormap = NULL;
	v.altersWeapon = actor->Inventory != NULL;
	if (v.altersWeapon) actor->Inventory->AlterWeaponSprite(&v.weaponVis);
	return v;
}

// [rc4l] Every player's camera and every camera texture's viewpoint, each once.
void FillViewSources()
{
	g_sources.clear();
	const auto add = [](AActor *actor)
	{
		const int r = RecordIndexOf(actor);
		if (r < 0) return;
		for (const ViewSource &v : g_sources) if (v.record == r) return;
		g_sources.push_back(TakeViewSource(r, actor));
	};
	for (int i = 0; i < MAXPLAYERS; i++)
		if (g_inGame[i]) add(players[i].camera != NULL ? (AActor *)players[i].camera : players[i].mo);
	g_cameras.clear();
	for (FCanvasTextureInfo *p = FCanvasTextureInfo::GetList(); p != NULL; p = p->Next)
	{
		add(p->Viewpoint);
		const CameraTexture c = { p->Texture, RecordIndexOf(p->Viewpoint), p->FOV, p->PicNum };
		g_cameras.push_back(c);
	}
}

bool SameSource(const ViewSource &a, const ViewSource &b)
{
	if (a.quakes.Size() != b.quakes.Size()) return false;
	for (unsigned i = 0; i < a.quakes.Size(); i++) if (memcmp(&a.quakes[i], &b.quakes[i], sizeof(FQuakeState)) != 0) return false;
	return a.record == b.record && a.chased == b.chased &&
		Same(a.chaseX, b.chaseX) && Same(a.chaseY, b.chaseY) && Same(a.chaseZ, b.chaseZ) && a.chaseSector == b.chaseSector && a.chaseTurn == b.chaseTurn && a.chasePortal == b.chasePortal && a.unrestricted == b.unrestricted &&
		a.altersWeapon == b.altersWeapon && a.weaponVis.colormap == b.weaponVis.colormap && Same(a.weaponVis.alpha, b.weaponVis.alpha) &&
		Same(a.weaponVis.RenderStyle, b.weaponVis.RenderStyle) && a.weaponVis.bFixedColormap == b.weaponVis.bFixedColormap;
}

// [rc4l] Writes a blended value into the copy, bumping the counter only when the copy moved.
bool Put(zx::Fixed &rc, zx::Fixed value)
{
	if (rc.Raw() == value.Raw()) return false;
	rc = value;
	return true;
}

} // namespace

Blends &GatheringBlends()
{
	return g_gathering;
}

unsigned int NextSerial()
{
	return g_lastSerial = ComputeNextSerial(g_lastSerial);
}

void SetViewFogCentreSource(AActor *(*find)(int player))
{
	g_viewFogCentreSource = find;
}

void SetExtraActorSource(int (*count)(), bool (*take)(int n, ActorRecord &out))
{
	g_extraCount = count;
	g_extraTake = take;
}

static void (*g_poseSource)() = NULL;   // [Doruk-Aksoy] features/net-snapshot's frame pose of its mirrors
static bool g_posing = false;           // [Doruk-Aksoy] whether PoseFrame is calling it
static int g_posed = 0;                 // [Doruk-Aksoy] the records this frame's call posed

void SetFramePoseSource(void (*pose)())
{
	g_poseSource = pose;
}

static void (*g_fillStall)() = NULL;   // [Doruk-Aksoy] features/frame's fua_debug_fill_us stall

void SetFillStall(void (*stall)())
{
	g_fillStall = stall;
}

bool PoseRecord(int index, unsigned int id, fixed_t x, fixed_t y, fixed_t z, angle_t angle)
{
	if (!ComputePoseAccepted(g_posing, index, (int)g_actors.size(), index >= 0 && index < (int)g_actors.size() ? g_actors[index].id : 0, id)) return false;
	ActorRecord &record = g_actors[index];
	ComputePose(record, x, y, z, angle);
	g_records.cullPoints[index] = CullPointOf(record);
	g_posed++;
	return true;
}

// [Kaori-Chani] features/net-snapshot: where the frame's blend draws a record, for its measure.
static bool GhostRecordDrawn(int index, unsigned int id, fixed_t frac, fixed_t out[3])
{
	if ((index < 0) || (index >= (int)g_actors.size()) || (g_actors[index].id != id))
		return false;
	const ActorRecord &r = g_actors[index];
	out[0] = r.PrevX + FixedMul(frac, r.x - r.PrevX);
	out[1] = r.PrevY + FixedMul(frac, r.y - r.PrevY);
	out[2] = r.PrevZ + FixedMul(frac, r.z - r.PrevZ);
	return true;
}

// [Kaori-Chani] features/net-snapshot: a record posed where the frame draws it, the fill's angle.
static bool GhostRecordPose(int index, unsigned int id, fixed_t x, fixed_t y, fixed_t z)
{
	if ((index < 0) || (index >= (int)g_actors.size()))
		return false;
	return PoseRecord(index, id, x, y, z, g_actors[index].angle);
}

// [Kaori-Chani] features/net-snapshot's mirrors at each frame's time: held leaves posed, and the
// rest measured with the stats on.
static void GhostPoseSource()
{
	zx::netsnapshot::GhostPoseFrame(&GhostRecordDrawn, &GhostRecordPose);
}
static const bool g_ghostPoseInstalled = (SetFramePoseSource(&GhostPoseSource), true);

// [Doruk-Aksoy] fua_dev_pose's class, read from the records alone as any pose source must, its text parsed again only when it changes.
static const PClass *DevPoseType(fixed_t &x, fixed_t &y)
{
	static FString parsedFrom;
	static const PClass *type = NULL;
	static fixed_t px = 0, py = 0;
	const char *const text = fua_dev_pose;
	if (parsedFrom.Compare(text) != 0)
	{
		parsedFrom = text;
		std::string name;
		double fx, fy;
		type = ComputeParsePoseSpec(text, name, fx, fy) ? PClass::FindClass(name.c_str()) : NULL;
		px = FLOAT2FIXED(fx);
		py = FLOAT2FIXED(fy);
	}
	x = px;
	y = py;
	return type;
}

void PoseFrame()
{
	fixed_t devX, devY;
	const PClass *const devType = DevPoseType(devX, devY);
	// [Doruk-Aksoy] fua_copy_check holds every record to its live actor, which a pose leaves on purpose.
	if ((g_poseSource == NULL && devType == NULL) || !g_levelLoaded || fua_copy_check) return;
	ZX_ZONE("copy/frame_pose");
	g_posed = 0;
	g_posing = true;
	if (g_poseSource != NULL) g_poseSource();
	if (devType != NULL)
		for (int i = 0; i < (int)g_actors.size(); i++)
			if (g_actors[i].type == devType) PoseRecord(i, g_actors[i].id, devX, devY, g_actors[i].z, g_actors[i].angle);
	g_posing = false;
	ZX_COUNT("copy/posed", "records", g_posed);
}

void TakeActor(AActor &live, ActorRecord &out)
{
#define ZX_ACTOR_FIELD(m) out.m = live.m;
#include "features/gamecopy/fields.h"
#undef ZX_ACTOR_FIELD
	out.who = &live;
	zx::smoothsteps::Place(live, out.x, out.y, out.z, out.PrevX, out.PrevY, out.PrevZ);
	if (zx::smoothsteps::PlaceTurn(live, out.angle, out.PrevAngle)) out.renderflags |= RF_INTERPOLATEANGLES;	// [Doruk-Aksoy] a sprite is drawn turning only under it
	// [Doruk-Aksoy] A sprite leans about the way it faces, so it is right from every side.
	const bool leans = (live.flags & MF_FLOAT) && zx::finechase::LeanDrawn(live, out.angle, out.roll, out.PrevRoll);
	out.leans = leans && !(live.renderflags2 & RF2_ANGLEDROLL);
	if (leans)
	{
		// [Doruk-Aksoy] Its lean must not turn its pixels square, which a sprite that rolls anyway chose for itself.
		if (!(live.renderflags & RF_ROLLSPRITE)) out.renderflags2 |= RF2_STRETCHPIXELS;
		out.renderflags |= RF_ROLLSPRITE | RF_ROLLCENTER;
		out.renderflags2 |= RF2_ANGLEDROLL;
	}
	// [MGOOOOOO] features/net-snapshot: the hidden actor a mirror stands for, which a view, a script and the flag commands reach.
	const bool mirror = (live.NetworkFlags & NETFL_MIRROR) != 0;
	const AActor *const behind = mirror ? zx::netsnapshot::ActorBehindMirror(&live) : NULL;
	const bool masterNoSee = (live.flags8 & MF8_MASTERNOSEE) != 0;
	const AActor *const master = masterNoSee && mirror ? zx::netsnapshot::MirrorHiddenFrom(&live) : static_cast<AActor *>(live.master);
	out.viewHider = zx::sprites::ComputeViewHider(behind != NULL ? behind : &live, master, masterNoSee);
	// [MGOOOOOO] Every mirror is parked without gravity, which a sprite's clip against the floor asks about.
	if (mirror && (zx::netsnapshot::ShownFlagWord(&live, zx::netsnapshot::SNAPFW_FLAGS) & MF_NOGRAVITY) == 0) out.flags &= ~MF_NOGRAVITY;
	if (live.rcSerial == kNoId) live.rcSerial = g_lastSerial = ComputeNextSerial(g_lastSerial);
	out.id = live.rcSerial;
	out.type = live.GetClass();
	out.target = live.target;
	out.nextInSector = -1;
	int sprite = live.sprite;
	fixed_t scaleX = live.scaleX, scaleY = live.scaleY;
	// [MGOOOOOO] The player whose body it is, a leftover one's included, and whose own body, which a snapshot mirror's flags and floor tint go by too.
	player_t *player = live.player;
	if (live.player != NULL) P_CheckPlayerSprite(&live, sprite, scaleX, scaleY);
	// [Kaori-Chani] features/net-snapshot: a mirror carries no player_t, so its skin comes
	// from the player the wire named.
	else if (mirror && live.IsKindOf(RUNTIME_CLASS(APlayerPawn)))
	{
		const int mirrorPlayer = zx::netsnapshot::MirrorPlayerNum(&live);
		if ((mirrorPlayer >= 0) && (mirrorPlayer < MAXPLAYERS))
		{
			player = &players[mirrorPlayer];
			P_CheckPlayerSpriteFor(&live, player, sprite, scaleX, scaleY);
		}
	}
	player_t *const bodyOf = player != NULL && player->mo != NULL && (mirror || player->mo == &live) ? player : NULL;
	// [Doruk-Aksoy] Its material from the hidden pawn a tid reaches, where a CLIENTSIDE script set one there.
	// [MGOOOOOO] Or from any hidden copy, looked up only where the two differ.
	if (behind != NULL && (behind->fua_material != live.fua_material || behind->fua_materialSlot != live.fua_materialSlot))
	{
		const zx::actormaterials::MaterialPick pick = zx::actormaterials::ComputeMirrorMaterial({ out.fua_material, out.fua_materialSlot },
			{ behind->fua_material, behind->fua_materialSlot }, zx::actormaterials::StartMaterial(behind));
		out.fua_material = pick.material;
		out.fua_materialSlot = pick.slot;
	}
	out.shownSprite = sprite;
	out.shownScaleX = scaleX;
	out.shownScaleY = scaleY;
	// [Doruk-Aksoy] A negative RenderRadius is never drawn, as in UZDoom, nor a snapshot client's hidden legacy copy, whose mirror is drawn instead.
	out.visible = live.IsVisibleToPlayer() && live.renderradius >= 0 && (live.STFlags & STFL_SNAPGHOSTHIDDEN) == 0;
	// [Doruk-Aksoy] A snapshot mirror shows the models its legacy copy was given, as its attached lights.
	out.changedModels = (behind != NULL ? behind : &live)->Ext().ChangedModels;
	// [Doruk-Aksoy] How far its models reach round it at its shown scale, at least its RenderRadius.
	zx::modelreach::ModelReach reach = ActorModelReach(zx::changemodel::FrameClassOf(out.changedModels, out.type), sprite);
	zx::modelreach::ComputeApplyRenderRadius(live.renderradius, reach);
	zx::modelreach::ComputeActorReach(reach, FIXED2FLOAT(scaleX), FIXED2FLOAT(scaleY), out.modelFootprint, out.modelReach);
	out.isPlayer = player != NULL;
	out.playerIndex = live.player != NULL ? int(live.player - players) : -1;
	out.inventory = live.IsKindOf(RUNTIME_CLASS(AInventory));
	player_t &me = players[consoleplayer];
	out.cameraIcon = !(me.cheats & CF_CHASECAM) && me.camera != NULL && me.camera->player != NULL && &live == me.camera->player->pIcon;
	// [MGOOOOOO] features/sticky: one stuck to the body the view is from is drawn at its StickHostAlpha there.
	out.alpha = zx::sticky::ViewerAlpha(&live, me.camera);
	// [Doruk-Aksoy] Its class's bob is read only for an actor that bobs, since that is a meta lookup.
	const bool bobs = (live.flags2 & MF2_FLOATBOB) != 0;
	out.bobPosition = bobs ? live.BobPosition() : 0;
	out.bobStrength = bobs ? live.BobStrength() : fixed_t(0);
	out.fillcolor = (live.RenderStyle.Flags & STYLEF_ColorIsFixed) ? live.Ext().fillcolor : 0;
	out.attackRadius = live.GetAttackRadius();
	out.attackHeight = live.GetAttackHeight();
	out.attackRise = zx::reversegravity::HitZ(&live, out.attackHeight) - live.z;
	out.attackSides = live.GetAttackSides();
	const zx::gamecopy::TintSubject tint = zx::gamecopy::TintSubjectOf(&live, bodyOf);
	out.playerBody = tint.playerBody;
	out.tintActive = tint.active;
	out.tintTexture = tint.texture;
	const ZxActorExt &ext = live.Ext();
	out.spriteOffsetX = ext.SpriteOffsetX;
	out.spriteOffsetY = ext.SpriteOffsetY;
	out.viewYaw = ext.ViewYaw;
	out.viewPitch = ext.ViewPitch;
	out.viewRoll = ext.ViewRoll;
	out.absViewAngles = (live.flags8 & MF8_ABSVIEWANGLES) != 0;
	out.spriteAngleLock = (live.flags7 & MF7_SPRITEANGLE) != 0;
	out.spriteAngle = FLOAT2ANGLE(ext.SpriteAngle);
	out.spriteRotation = FLOAT2ANGLE(ext.SpriteRotation);
	out.halfTurned = zx::reversegravity::HalfTurned(&live);
	out.reversed = zx::reversegravity::Reversed(&live);
	// [Doruk-Aksoy] features/decorate-uzdoom/spritelook: where an interpolating sprite starts this tic, read only when kept this tic, a player's scale and a sticky view's alpha never blended.
	const zx::decorateuzdoom::ShownStarts starts = zx::decorateuzdoom::ShownStartsOf(live,
		out.shownScaleX, out.shownScaleY, out.alpha);
	out.prevPitch = fixed_t::FromRaw(starts.pitch);
	out.prevScaleX = fixed_t::FromRaw(starts.scaleX);
	out.prevScaleY = fixed_t::FromRaw(starts.scaleY);
	out.prevAlpha = fixed_t::FromRaw(starts.alpha);
	out.lightLevel = ext.LightLevel;
	out.addLightLevel = (live.flags8 & MF8_ADDLIGHTLEVEL) != 0;
	out.visibleStartAngle = ext.VisibleStartAngle;
	out.visibleEndAngle = ext.VisibleEndAngle;
	out.visibleStartPitch = ext.VisibleStartPitch;
	out.visibleEndPitch = ext.VisibleEndPitch;
	out.angledRollOffset = ext.AngledRollOffset;
}

const ActorRecord *Actors(int &count)
{
	count = (int)g_actors.size();
	return g_actors.empty() ? NULL : &g_actors[0];
}

const ActorCullPoint *ActorCullPoints(int &count)
{
	count = (int)g_cullPoints.size();
	return g_cullPoints.empty() ? NULL : &g_cullPoints[0];
}

const ActorRecord *Record(int n)
{
	return ComputeHoldsRecord(n, (int)g_actors.size()) ? &g_actors[n] : NULL;
}

int IndexOf(const ActorRecord *r)
{
	return r != NULL && !g_actors.empty() && r >= &g_actors[0] && r < &g_actors[0] + g_actors.size() ? int(r - &g_actors[0]) : -1;
}

const ActorRecord *RecordOf(const AActor *actor)
{
	return Record(RecordIndexOf(actor));
}

const ActorRecord *RecordById(unsigned int id)
{
	if (id == kNoId) return NULL;
	if (!g_byIdBuilt)
	{
		g_byId.clear();
		for (size_t i = 0; i < g_actors.size(); i++) g_byId[g_actors[i].id] = (int)i;
		g_byIdBuilt = true;
	}
	const auto it = g_byId.find(id);
	if (it != g_byId.end()) return &g_actors[it->second];
	ZX_COUNT("copy/stale_ids", "lookups", 1);   // [rc4l] a cached id whose actor the copy no longer holds
	return NULL;
}

int CopyTic()
{
	return g_filled.tic;
}

// [rc4l] The tic and the server packets applied as of now, which the copy is taken at.
FillStamp StampOfNow()
{
	FillStamp s;
	s.tic = gametic;
	s.packets = zx::netclient::CopyPackets();
	return s;
}

int CopyLevel()
{
	return g_level;
}

const LevelRecord &Level()
{
	return g_level_;
}

const zx::postprocess::ShaderTable &LevelShaders() { return g_levelShaders; }
const zx::actormaterials::InstanceTable &LevelActorMaterials() { return g_levelActorMaterials; }
const zx::viewfog::FogTable &LevelViewFog() { return g_levelViewFog; }
int ViewFogCentreRecord() { return g_viewFogCentre; }

namespace {

zx::postprocess::DrawnShaders DrawnPostShaders()
{
	const zx::postprocess::DrawnShaders drawn = { &g_levelShaders, g_level_.maptime };
	return drawn;
}

// [Doruk-Aksoy] features/postprocess sits below the copy, so the shader state the frame draws reaches it through what this installs.
const bool g_bDrawnShadersInstalled = ( zx::postprocess::SetDrawnShaders( &DrawnPostShaders ), true );

} // namespace

const std::vector<CameraTexture> &CameraTextures()
{
	return g_cameras;
}

const PlayerRecord *Player(int n)
{
	return n >= 0 && n < MAXPLAYERS && g_inGame[n] ? &g_players[n] : NULL;
}

const ViewSource *ViewSourceOf(int record)
{
	for (const ViewSource &v : g_sources) if (v.record == record) return &v;
	return NULL;
}

int g_viewCamera = -1;   // [rc4l] the record R_SetupFrame last set a view up from

const ActorRecord *ViewCamera()
{
	return Record(g_viewCamera);
}

void SetViewCamera(int record)
{
	g_viewCamera = record;
}

const ActorRecord *CameraOf(int n)
{
	const PlayerRecord *p = Player(n);
	return p != NULL ? Record(p->camera) : NULL;
}

const pspdef_t *Layer(const PlayerRecord &player, int layer)
{
	for (const pspdef_t &l : player.layers) if (l.layer == layer) return &l;
	return NULL;
}

void AddScreenBlend(const ScreenBlendLayers &s, float blend[4])
{
	if (!s.applies) return;
	for (const BlendLayer &l : s.layers) V_AddBlend(l.r, l.g, l.b, l.a, blend);
	if (blend[3] > s.cap) blend[3] = s.cap;
}

int SkyBoxOf(const sector_t *sector, int plane)
{
	// [Doruk-Aksoy] By address, so a sector from outside sectors is none rather than an index GCC's division made up.
	const ptrdiff_t i = ComputeIndexIn(sector, sectors, numsectors);
	return i >= 0 && i * 2 + 1 < (ptrdiff_t)g_skyBoxes.size() ? g_skyBoxes[i * 2 + plane] : -1;
}

int WallSkyBoxOf(unsigned slot)
{
	return slot < g_slotSkyBoxes.size() ? g_slotSkyBoxes[slot] : -1;
}

PortalHorizon SlotHorizonOf(unsigned slot)
{
	if (slot < g_slotHorizons.size()) return g_slotHorizons[slot];
	const PortalHorizon none = { zx::portaltable::PortalHorizonKind::kNone, -1 };
	return none;
}

PortalHorizon PlaneHorizonOf(const sector_t *sector, int plane)
{
	const ptrdiff_t i = ComputeIndexIn(sector, sectors, numsectors);
	return SlotHorizonOf(i >= 0 && i * 2 + 1 < (ptrdiff_t)g_planeSlots.size() ? g_planeSlots[i * 2 + plane] : zx::portaltable::kNoPortalSlot);
}

int DefaultSkyBox()
{
	return g_defaultSkyBox;
}

unsigned FillCount()
{
	return g_fills;
}

const int *WideActors(int &count)
{
	count = (int)g_wide.size();
	return g_wide.empty() ? NULL : &g_wide[0];
}

const int *ReachingActors(int &count)
{
	count = (int)g_records.reaching.size();
	return g_records.reaching.empty() ? NULL : &g_records.reaching[0];
}

int FirstActorIn(const sector_t *sector)
{
	const ptrdiff_t i = ComputeIndexIn(sector, sectors, numsectors);
	return i >= 0 && i < (ptrdiff_t)g_firstIn.size() ? g_firstIn[i] : -1;
}

fixed_t BobOffset(const ActorRecord &a, fixed_t ticfrac)
{
	return (a.flags2 & MF2_FLOATBOB) ? AActor::BobOffsetAt(a.bobPosition, a.bobStrength, ticfrac) : 0;
}

void InitLevel()
{
	g_levelLoaded = true;
	for (int i = 0; i < numsectors; i++) { TakeSector(sectors[i]); sectors[i].rcShape = sectors[i].rcPlacement = sectors[i].rcLook = 0; }
	for (int i = 0; i < numsides; i++) { TakeSide(sides[i]); sides[i].rcShape = 0; }
	for (int i = 0; i < numlines; i++) TakeLine(lines[i]);
	for (int i = 0; i < numvertexes; i++) TakeVertex(vertexes[i]);
	g_planeSerial.fetch_add(1, std::memory_order_relaxed);
	g_blends.Clear();
	g_gathering.Clear();
	KeepAllTaken();
	// [Doruk-Aksoy] What a save restores after this is written without the setters, so the first scan of a level compares every item.
	ResetNoted(true);
	ResetDecalSides();
	// [Doruk-Aksoy] Every sector was taken above unlisted, so the sector light table reads them all.
	ComputeLogReset(g_sectorsTaken, numsectors, true);
	g_prescan.stamp.found = false;
	g_heldMade = ActorListStamp();
	g_preTakenFresh = false;
	g_actors.clear();
	g_cullPoints.clear();
	g_records.wide.clear();
	g_records.reaching.clear();
	g_records.nearPlanes.clear();
	g_byIdBuilt = false;
	g_level++;
	g_firstIn.clear();
	g_skyBoxes.clear();
	g_skyViewpoints.clear();
	g_slotSkyBoxes.clear();
	// [Doruk-Aksoy] The portal slots map setup gave, so a flat baked before the first fill already gives way to its horizon.
	g_planeSlots.resize((size_t)numsectors * 2);
	for (int i = 0; i < numsectors; i++)
		for (int pos = 0; pos < 2; pos++) g_planeSlots[i * 2 + pos] = sectors[i].Portals[pos];
	TakeSlotHorizons();
	g_defaultSkyBox = -1;
	g_sources.clear();
	g_cameras.clear();
	g_viewCamera = -1;
	for (int i = 0; i < MAXPLAYERS; i++) g_inGame[i] = false;
	g_filled = FillStamp();
	TakeLevel(g_level_);
	InitXFloors();
	InitLights();
	InitSeen();
	InitPolyBSPs();
	// [rc4l] features/handoff: room for what a level's scripts add while its tics run, so the arrays a frame reads do not move under it.
	TexMan.ReserveHeadroom(1024);
	for (int i = 0; i < NUM_TRANSLATION_TABLES; i++) translationtables[i].Grow(256);
}

void ForgetLevel()
{
	g_levelLoaded = false;
	ResetNoted(false);
	ComputeLogReset(g_sectorsTaken, 0, true);
	// [Doruk-Aksoy] The actors the held list points at are about to be freed.
	g_held.clear();
	g_heldMade = ActorListStamp();
	g_preTakenFresh = false;
	ResetDecalSides();
	ForgetXFloors();
	InitPolyBSPs();
	InitLights();
	g_firstIn.clear();
	g_skyViewpoints.clear();
	g_planeSlots.clear();
}

void FillMap()
{
	if (ComputeFillDue(StampOfNow(), g_filled)) FillNow();
}

zx::frame::OracleTally g_prescanCheck;   // [rc4l] fua_copy_prescan_check's count since the last report
int g_prescanListed = 0;                 // [rc4l] and how many of its fills took the actor list too
int g_prescanKept = 0;                   // [Doruk-Aksoy] and how many kept the last fill's

// [rc4l] One thing the tic's end scan or the change logs missed counted, the first few described.
void PrescanMissed(const char *what, int index)
{
	if (zx::frame::ComputeOracleDiffer(g_prescanCheck, 6)) zx::frame::ComputeOracleNote(g_prescanCheck, "  %s %d changed past the tic's end scan or the change logs\n", what, index);
}

// [Doruk-Aksoy] Each of count items the whole-map scan would take that is no candidate counted, none when the fill compared them whole (candidates NULL).
template <class Changed> void CheckCandidates(const char *what, int count, const std::vector<int> *candidates, Changed changed)
{
	if (candidates == NULL) return;
	for (int i = 0; i < count; i++)
		if (changed(i) && !std::binary_search(candidates->begin(), candidates->end(), i)) PrescanMissed(what, i);
}

// [rc4l] Of what the fill did not compare whole: an item the whole-map scan would take that is no candidate, a side changed with no note, a side holding decals the listing did not find, an actor list or sector links unlike the game's now.
void CheckFill(const std::vector<int> *sectorCandidates, const std::vector<int> *sideCandidates, const std::vector<int> *lineCandidates, bool decalsListed, bool listed,
	bool kept)
{
	g_prescanCheck.checked++;
	CheckCandidates("sector", numsectors, sectorCandidates, [](int i) { return SectorChange(sectors[i]) != 0; });
	CheckCandidates("side", numsides, sideCandidates, [](int i) { return SideChange(sides[i]) != 0; });
	CheckCandidates("line", numlines, lineCandidates, [](int i) { return LineChange(lines[i]) != 0; });
	// [Doruk-Aksoy] The slice takes such an item, but only once it comes round, which on Sunder's 65,929 sides is two seconds.
	if (sectorCandidates != NULL && g_sectorsNoted.untracked > 0) PrescanMissed("sectors changed with no note, count", g_sectorsNoted.untracked);
	if (sideCandidates != NULL && g_sidesNoted.untracked > 0) PrescanMissed("sides changed with no note, count", g_sidesNoted.untracked);
	if (lineCandidates != NULL && g_linesNoted.untracked > 0) PrescanMissed("lines changed with no note, count", g_linesNoted.untracked);
	const int decals = decalsListed ? DecalSidesMissed() : 0;
	if (decals > 0) PrescanMissed("sides holding decals, count", decals);
	static std::vector<AActor *> now, mirrored;
	static std::vector<int> firstIn, next;
	// [Doruk-Aksoy] The arrays every actor list is read from, held to the thinker lists themselves on every fill.
	WalkActors(now);
	mirrored.clear();
	ForEachMirroredActor([](AActor *a) { mirrored.push_back(a); });
	if (now != mirrored) PrescanMissed("thinker arrays, actors", (int)now.size());
	if (!listed && !kept) return;
	// [Doruk-Aksoy] A kept list's links are read again by the fill, so only the list is held to the game's.
	if (kept)
	{
		g_prescanKept++;
		if (now != g_held) PrescanMissed("kept actor list, length", (int)now.size());
		return;
	}
	g_prescanListed++;
	if (now != g_listed) { PrescanMissed("actor list, length", (int)now.size()); return; }
	LinkListed(now, firstIn, next);
	if (firstIn != g_listedFirstIn || next != g_listedNext) PrescanMissed("sector links, actors", (int)now.size());
}

// [Doruk-Aksoy] Once the fill has merged them, a seen bit unlike the live map's.
void CheckSeen()
{
	const int seen = SeenMissed();
	if (seen > 0) PrescanMissed("seen bits, count", seen);
}

// [Doruk-Aksoy] Each record the tic's end took and the handoff swapped in, against its actor taken now, which a change made between the two would part.
void CheckPreTaken()
{
	ActorRecord fresh;
	for (int i = 0; i < (int)g_held.size(); i++)
	{
		TakeActor(*g_held[i], fresh);
		fresh.nextInSector = g_actors[i].nextInSector;
		const char *const why = ActorDiffers(g_actors[i], fresh);
		if (why != NULL && zx::frame::ComputeOracleDiffer(g_prescanCheck, 6))
			zx::frame::ComputeOracleNote(g_prescanCheck, "  pre-taken record %d (%s)'s %s is not its actor's at the handoff\n", i, g_held[i]->GetClass()->TypeName.GetChars(), why);
	}
}

// [Doruk-Aksoy] Each light record the tic's end took and the handoff swapped in, against its light taken now.
void CheckPreTakenLights()
{
	const char *why = NULL;
	const int missed = PreTakenLightsMissed(why);
	if (missed > 0 && zx::frame::ComputeOracleDiffer(g_prescanCheck, 6))
		zx::frame::ComputeOracleNote(g_prescanCheck, "  %d pre-taken light records are not their lights' at the handoff, the first by its %s\n", missed, why);
}

// [Doruk-Aksoy] The light lists and sky viewpoints kept from fill to fill, against the live ones.
void CheckKept()
{
	const int lists = LightListsMissed();
	if (lists > 0) PrescanMissed("subsector light lists, count", lists);
	int skies = g_defaultSkyBox != RecordIndexOf(P_GetDefaultSkybox()) ? 1 : 0;
	for (int i = 0; i < numsectors; i++)
		for (int pos = 0; pos < 2; pos++)
			if (g_skyViewpoints[i * 2 + pos] != sectors[i].GetSkyBox(pos) || g_planeSlots[i * 2 + pos] != sectors[i].Portals[pos]) skies++;
	if (skies > 0) PrescanMissed("sky boxes, count", skies);
}

// [Doruk-Aksoy] The floor and ceiling marks the tic's end took and the handoff took from there, against the live ones.
void CheckPreTakenMarks()
{
	const char *why = NULL;
	const int marks = PreTakenFlatDecalsMissed(why);
	if (marks > 0 && zx::frame::ComputeOracleDiffer(g_prescanCheck, 6))
		zx::frame::ComputeOracleNote(g_prescanCheck, "  %d pre-taken floor and ceiling marks are not the live ones at the handoff, the first by its %s\n", marks, why);
}

// [rc4l] When a scan is found or a fill is taken: this fill of this level after this many effects, over the map as it is.
// [Doruk-Aksoy] A client's notes count too, since an actor its take-back parse spawns may change the map as a SkyCamCompat does.
PrescanStamp StampNow(bool found)
{
	const PrescanStamp s = { found, g_fills, g_level, zx::handoff::EffectsRun(), g_actorLists, numsectors, numsides, numlines, zx::netclient::MapWrites(),
		zx::netclient::CopyPackets(), zx::net::InClientMode() ? g_notes : 0u };
	return s;
}

void NoteThinkerAdded(DThinker *thinker, int bucket)
{
	thinker->rcOrderSlot = ComputeOrderAppend(g_order, bucket, thinker);
	thinker->rcOrderBucket = thinker->rcOrderSlot < 0 ? -1 : bucket;
}

void NoteThinkerRemoved(DThinker *thinker)
{
	if (thinker->rcOrderBucket >= 0) ComputeOrderRemove(g_order, thinker->rcOrderBucket, thinker->rcOrderSlot, thinker);
	thinker->rcOrderBucket = thinker->rcOrderSlot = -1;
}

// [Doruk-Aksoy] A sector outside the map's, as a trace's dummy or the automap's fake flats, is no live one, so its note is dropped rather than voiding the log.
void NoteSectorChanged(const sector_t *sector)
{
	const int i = ComputeIndexIn((uintptr_t)sector, (uintptr_t)sectors, sizeof(sector_t), numsectors);
	if (i < 0) return;
	g_notes++;
	ComputeLogNote(g_sectorsNoted.log, i);
}

void NoteSideChanged(const side_t *side)
{
	g_notes++;
	ComputeLogNote(g_sidesNoted.log, ComputeIndexIn((uintptr_t)side, (uintptr_t)sides, sizeof(side_t), numsides));
}

// [Doruk-Aksoy] Likewise a line outside the map's, as the stack lines A_LineEffect translates.
void NoteLineChanged(const line_t *line)
{
	const int i = ComputeIndexIn((uintptr_t)line, (uintptr_t)lines, sizeof(line_t), numlines);
	if (i < 0) return;
	g_notes++;
	ComputeLogNote(g_linesNoted.log, i);
}

// [Doruk-Aksoy] Counted as a note, so a map reset a threaded client parses at its take-back voids the tic's end scan.
void NoteMapLoaded()
{
	g_notes++;
	g_sectorsNoted.log.whole = g_sidesNoted.log.whole = g_linesNoted.log.whole = true;
	NoteSubsectorsLoaded();
	ResetDecalSides();
}

// [Doruk-Aksoy] The items of a kind changed since the copy last took them: those noted that differ, and any in this listing's slice that differ unnoted, which are counted.
template <class Changed> static void ListNoted(NotedKind &k, int count, std::vector<int> &out, Changed changed)
{
	k.untracked = 0;
	if (k.log.whole || k.log.noted.size() != (size_t)count)
	{
		ListChanges(count, out, changed);
		return;
	}
	out.clear();
	for (int i : k.log.list) if (changed(i)) out.push_back(i);
	int lo, hi;
	ComputeVerifySlice(count, kVerifySlice, k.slice, lo, hi);
	for (int i = lo; i < hi; i++)
		if (!k.log.noted[i] && changed(i))
		{
			out.push_back(i);
			k.untracked++;
		}
}

// [Doruk-Aksoy] The sectors, sides and lines changed since the copy last took them, each against its taken state, counting what no setter noted.
static void ListNotedChanges(std::vector<int> &sectorsOut, std::vector<int> &sidesOut, std::vector<int> &linesOut)
{
	{ ZX_ZONE("copy/prescan_sectors"); ListNoted(g_sectorsNoted, numsectors, sectorsOut, [](int i) { return SectorChangeFrom(g_sectorTaken[i], sectors[i]) != 0; }); }
	{ ZX_ZONE("copy/prescan_sides"); ListNoted(g_sidesNoted, numsides, sidesOut, [](int i) { return SideChangeFrom(g_sideTaken[i], sides[i]) != 0; }); }
	{ ZX_ZONE("copy/prescan_lines"); ListNoted(g_linesNoted, numlines, linesOut, [](int i) { return LineChangeFrom(g_lineTaken[i], lines[i]) != 0; }); }
	ZX_COUNT("copy/sectors_untracked", "sectors", g_sectorsNoted.untracked);
	ZX_COUNT("copy/sides_untracked", "sides", g_sidesNoted.untracked);
	ZX_COUNT("copy/lines_untracked", "lines", g_linesNoted.untracked);
}

void ScanAtTicEnd()
{
	ZX_ZONE("copy/prescan");
	g_prescan.stamp.found = false;
	g_preTakenFresh = false;
	// [Doruk-Aksoy] A fill that cannot trust a scan, as an inline client's, only had its frames held back by one.
	if (!ComputePrescanWanted(MapScanUntrusted())) return;
	if (g_sectorTaken.size() != (size_t)numsectors || g_sideTaken.size() != (size_t)numsides || g_lineTaken.size() != (size_t)numlines) return;
	// [rc4l] Each part timed on its own, since in a Complex Doom fight the whole was a quarter of the tic.
	ListNotedChanges(g_prescan.sectors, g_prescan.sides, g_prescan.lines);
	{ ZX_ZONE("copy/prescan_decals"); ScanDecalSides(); }
	{ ZX_ZONE("copy/prescan_seen"); ScanSeen(g_prescan.sectors, g_prescan.lines); }
	// [Doruk-Aksoy] The actors' half only where the fill can trust it, since a client's ghost mirrors are relinked at every fill.
	const bool actors = !ActorScanUntrusted();
	if (actors)
	{
		static ActorChains chains;
		{ ZX_ZONE("copy/prescan_actors"); ListActors(g_listed, chains); }
		{ ZX_ZONE("copy/prescan_links"); LinkChains(g_listed, chains, g_listedFirstIn, g_listedNext); }
		{ ZX_ZONE("copy/prescan_lights"); ScanLights(); }
	}
	g_prescan.stamp = StampNow(true);
	if (actors) PreTakeActors();
}

bool DrainTakenSectors(std::vector<int> &out) { return ComputeLogDrain(g_sectorsTaken, numsectors, out); }

// [Kaori-Chani] The record each player is drawn from, a mirror's where they have one.
static int g_shownRecord[MAXPLAYERS];

void NoteShownPlayers(fixed_t frac)
{
	zx::netsnapshot::NoteShownFrame(CopyTic(), frac);
	for (int p = 0; p < MAXPLAYERS; ++p)
	{
		const ActorRecord *const r = (g_fills > 0) ? Record(g_shownRecord[p]) : NULL;
		if (r == NULL)
			continue;
		const fixed_t at[3] = { r->PrevX + FixedMul(frac, r->x - r->PrevX),
			r->PrevY + FixedMul(frac, r->y - r->PrevY),
			r->PrevZ + FixedMul(frac, r->z - r->PrevZ) };
		zx::netsnapshot::NoteShownPlayer(p, at);
	}
}

// [Doruk-Aksoy] What the frames after this fill blend, read off the live interpolations, which no step of the fill writes.
static void GatherBlends()
{
	g_gathering.Clear();
	interpolator.CopyForRender();
	// [Doruk-Aksoy] By sector, so BlendMap's lanes can each take whole ones; a sector's floor and ceiling blend alike in either order.
	std::sort(g_gathering.planes.begin(), g_gathering.planes.end(), [](const PlaneBlend &a, const PlaneBlend &b) { return a.sector < b.sector; });
}

// [Doruk-Aksoy] Gathered on a lane beside the fill's other steps, as 900 interpolations took 0.22 ms of an Ar Luminae tic's; or at the end where that pool has a job already.
static bool g_gatherBeside = false;
static void BeginBlendGather()
{
	zx::jobs::JobPool &pool = zx::jobs::BesidePool();
	g_gatherBeside = !pool.Begun();
	static auto gather = [](int, int) { ZX_ZONE("copy/interp_gather"); GatherBlends(); };
	if (g_gatherBeside) pool.Begin(1, gather);
}
static void FinishBlendGather()
{
	if (g_gatherBeside) zx::jobs::BesidePool().Finish();
	else GatherBlends();
}

void FillNow()
{
	// [rc4l] Between a level's data being freed and the next set up, as at the full console endgame leaves, there is nothing to copy.
	if (!g_levelLoaded) return;
	// [Kaori-Chani] features/net-snapshot: the ghost table is mirrored here, ahead of the walk
	// below, so this copy carries the mirrors it makes rather than the previous frame's.
	{ ZX_ZONE("copy/ghost_frame"); zx::netsnapshot::GhostFrame(); }   // [Doruk-Aksoy] timed apart from the fill's own steps
	if (g_fillStall != NULL) g_fillStall();   // [Doruk-Aksoy] fua_debug_fill_us
	g_filled = StampOfNow();
	ZX_SEAM("copy/fill", Handoff);
	// [rc4l] Whether the tic's end found the map's changes, which spares the handoff comparing the whole map (Sunder MAP16's 62,000 sides) while the frames wait.
	const bool client = zx::net::InClientMode();
	const bool scanned = ComputePrescanFresh(g_prescan.stamp, StampNow(true), MapScanUntrusted());
	const bool listed = ComputeActorScanFresh(g_prescan.stamp, StampNow(true), ActorScanUntrusted());
	// [Doruk-Aksoy] A client's tics leave no scan, so its fill lists the sides from their logs itself, where comparing all 65,929 of Sunder MAP11's took 5 ms of a DnD client's tic.
	const bool logged = ComputeFillListsNoted(scanned, client);
	// [Doruk-Aksoy] A client fills on almost every frame a server packet reaches, and between its tics no thinker joins or leaves a list 97% of the time.
	const bool kept = !listed && ComputeActorListKept(g_heldMade, ListStampNow());
	g_prescan.stamp.found = false;
	g_fills++;
	BeginBlendGather();
	ZX_COUNT("copy/prescanned", "fills", scanned ? 1 : 0);
	if (g_sectorTaken.size() != (size_t)numsectors || g_sideTaken.size() != (size_t)numsides || g_lineTaken.size() != (size_t)numlines) KeepAllTaken();
	static std::vector<int> seenSectors, seenLines, blendedSectors, blendedSides, loggedSectors, loggedSides, loggedLines, sectorCandidates, sideCandidates, lineCandidates;
	static std::vector<int> sectorsTaken, sidesTaken, linesTaken;
	// [rc4l] Each step timed on its own, since on Sunder MAP16 the fill was 5 ms a tic and only the actor, light, decal and particle steps said where.
	bool seenLeft;
	{ ZX_ZONE("copy/seen_merge"); seenLeft = MergeSeen(scanned, seenSectors, seenLines); }
	if (logged)
	{
		{ ZX_ZONE("copy/noted_list"); ListNotedChanges(loggedSectors, loggedSides, loggedLines); }
		{ ZX_ZONE("copy/decal_list"); ScanDecalSides(); }
	}
	blendedSectors.clear();
	blendedSides.clear();
	for (const PlaneBlend &b : g_blends.planes) blendedSectors.push_back(b.sector);
	for (const ScrollBlend &b : g_blends.scrolls) blendedSectors.push_back(b.sector);
	for (const WallBlend &b : g_blends.walls) blendedSides.push_back(b.side);
	const bool mapListed = scanned || logged;
	ComputeTakeCandidates(scanned ? g_prescan.sectors : logged ? loggedSectors : kNoneScanned, blendedSectors, seenSectors, numsectors, sectorCandidates);
	ComputeTakeCandidates(scanned ? g_prescan.sides : logged ? loggedSides : kNoneScanned, blendedSides, kNoneScanned, numsides, sideCandidates);
	ComputeTakeCandidates(scanned ? g_prescan.lines : logged ? loggedLines : kNoneScanned, kNoneScanned, seenLines, numlines, lineCandidates);
	if (fua_copy_prescan_check)
		CheckFill(mapListed ? &sectorCandidates : NULL, mapListed ? &sideCandidates : NULL, mapListed ? &lineCandidates : NULL, mapListed, listed, kept);
	{ ZX_ZONE("copy/sector_fill"); FillChanged(numsectors, sectorCandidates, mapListed, [](int i) { return SectorChange(sectors[i]); }, FillSector, sectorsTaken, true); }
	for (int i : sectorsTaken) ComputeLogNote(g_sectorsTaken, i);
	{
		ZX_ZONE("copy/xfloor_fill");
		// [Doruk-Aksoy] The sectors taken, and those the frames blended, which the fill put back to their tic's planes.
		static std::vector<int> xfloorKeys, xfloorsMissed;
		xfloorKeys.assign(sectorsTaken.begin(), sectorsTaken.end());
		xfloorKeys.insert(xfloorKeys.end(), blendedSectors.begin(), blendedSectors.end());
		xfloorsMissed.clear();
		FillXFloors(xfloorKeys.data(), (int)xfloorKeys.size(), fua_copy_prescan_check ? &xfloorsMissed : NULL);
		for (int s : xfloorsMissed) PrescanMissed("3D floor copy of sector", s);
	}
	{
		ZX_ZONE("copy/side_fill");
		FillChanged(numsides, sideCandidates, mapListed, [](int i) { return SideChange(sides[i]); }, FillSide, sidesTaken, true);
		ZX_COUNT("copy/sides_taken", "sides", sidesTaken.size());
	}
	{ ZX_ZONE("copy/line_fill"); FillChanged(numlines, lineCandidates, mapListed, [](int i) { return LineChange(lines[i]); }, FillLine, linesTaken, false); }   // [Doruk-Aksoy] not on the lanes, as two lines can share a side
	// [Doruk-Aksoy] A whole compare found every sector and line whose seen bit changed, so only those bits are read again.
	if (seenLeft) { ZX_ZONE("copy/seen_take"); TakeChangedSeen(sectorsTaken, linesTaken); }
	if (fua_copy_prescan_check) CheckSeen();
	{ ZX_ZONE("copy/polyobj_fill"); FillPolyobjects(); FillPolyBSPs(); }
	TakeLevel(g_level_);
	FillActors(listed, kept);
	// [Kaori-Chani] features/net-snapshot: its posed mirrors' records, while their indices hold.
	zx::netsnapshot::GhostFillTaken();
	for (int p = 0; p < MAXPLAYERS; ++p)
		g_shownRecord[p] = playeringame[p]
			? RecordIndexOf((p == consoleplayer) ? players[p].mo
				: zx::netsnapshot::DrawnPlayerActor(p)) : -1;
	if (fua_copy_prescan_check && g_lastFillPreTaken) CheckPreTaken();
	FillLights(listed, g_lastFillPreTaken);
	if (fua_copy_prescan_check && g_lastFillPreTaken) CheckPreTakenLights();
	FillParticles();
	FillDecals(mapListed, g_lastFillPreTaken);
	{ ZX_ZONE("copy/view_fill"); FillSkyBoxes(sectorsTaken); FillPlayers(); FillViewSources(); }
	// [Doruk-Aksoy] After the actors, whose records the fog's centre is found among.
	g_viewFogCentre = g_viewFogCentreSource != NULL ? RecordIndexOf(g_viewFogCentreSource(consoleplayer)) : -1;
	if (fua_copy_prescan_check) CheckKept();
	if (fua_copy_prescan_check && g_lastFillPreTaken) CheckPreTakenMarks();
	{ ZX_ZONE("copy/interp_fill"); FinishBlendGather(); }
	g_blends.planes.swap(g_gathering.planes);
	g_blends.scrolls.swap(g_gathering.scrolls);
	g_blends.walls.swap(g_gathering.walls);
	g_blends.polys.swap(g_gathering.polys);
	// [Doruk-Aksoy] Every change up to now is taken, whichever way the items were found, so the logs start over.
	RestartNoted(g_sectorsNoted, numsectors);
	RestartNoted(g_sidesNoted, numsides);
	RestartNoted(g_linesNoted, numlines);
}

unsigned PlaneSerial() { return g_planeSerial.load(std::memory_order_relaxed); }

// [Doruk-Aksoy] Moving planes a lane blends at a time.
static const int kBlendChunk = 128;

void BlendMap(fixed_t smoothratio)
{
	ZX_SEAM("copy/blend", Main);
	static std::vector<int> planesMoved;   // [Doruk-Aksoy] the sectors whose plane moved, which the 3D floors following them follow
	ZX_COUNT("copy/blend_planes", "planes", g_blends.planes.size());
	ZX_COUNT("copy/blend_polys", "polyobjects", g_blends.polys.size());
	// [Doruk-Aksoy] Across the lanes, each sector's planes in one chunk of the sorted list, since Ar Luminae's 1,690 moving planes took 0.25 ms of every frame.
	static std::vector<zx::jobs::Part<int>> movedParts;
	zx::jobs::JobPool &pool = zx::jobs::Pool();
	const int planes = (int)g_blends.planes.size(), chunk = zx::jobs::ComputeChunkFor(planes, kBlendChunk, pool.Workers());
	zx::jobs::ComputeEmptyParts(movedParts, zx::jobs::ComputeChunkCount(planes, chunk));
	std::atomic<unsigned> reshaped(0);
	const auto sectorOf = [](int i) { return g_blends.planes[i].sector; };
	auto blendPlanes = [&](int lo, int hi, int)
	{
		std::vector<int> &into = movedParts[lo / chunk].items;
		unsigned shaped = 0;
		for (int i = zx::jobs::ComputeRunStart(lo, planes, sectorOf), to = zx::jobs::ComputeRunStart(hi, planes, sectorOf); i < to; i++)
		{
			const PlaneBlend &b = g_blends.planes[i];
			sector_t &s = sectors[b.sector];
			const int pos = b.ceiling ? sector_t::ceiling : sector_t::floor;
			secplane_core_t &plane = b.ceiling ? s.rc.ceilingplane : s.rc.floorplane;
			const bool planeMoved = Put(plane.d, ComputeBlendFixed(b.oldD, b.curD, smoothratio));
			if (planeMoved) into.push_back(b.sector);
			if (!Put(s.rc.planes[pos].TexZ, ComputeBlendFixed(b.oldTexZ, b.curTexZ, smoothratio)) && !planeMoved) continue;
			s.rcShape++;
			shaped++;
		}
		reshaped.fetch_add(shaped, std::memory_order_relaxed);
	};
	if (planes > 0) { ZX_ZONE("copy/plane_blend"); pool.ParallelChunks(planes, chunk, blendPlanes); }
	g_planeSerial.fetch_add(reshaped.load(), std::memory_order_relaxed);
	static std::vector<int> movedStarts;
	zx::jobs::ComputeJoinParts(movedParts, planesMoved, movedStarts);
	for (const ScrollBlend &b : g_blends.scrolls)
	{
		sector_t &s = sectors[b.sector];
		FTransform &xform = s.rc.planes[b.ceiling ? sector_t::ceiling : sector_t::floor].xform;
		bool moved = Put(xform.xoffs, ComputeBlendFixed(b.oldX, b.curX, smoothratio));
		moved |= Put(xform.yoffs, ComputeBlendFixed(b.oldY, b.curY, smoothratio));
		if (moved) Bump(s, kPlacement);
	}
	for (const WallBlend &b : g_blends.walls)
	{
		side_t &d = sides[b.side];
		bool moved = Put(d.rc.textures[b.part].xoffset, ComputeBlendFixed(b.oldX, b.curX, smoothratio));
		moved |= Put(d.rc.textures[b.part].yoffset, ComputeBlendFixed(b.oldY, b.curY, smoothratio));
		if (moved) d.rcShape++;
	}
	static std::vector<PolyAway> away;
	away.clear();
	for (const PolyBlend &b : g_blends.polys)
	{
		bool moved = false, off = false;
		for (size_t i = 0; i < b.vertex.size(); i++)
		{
			vertex_t &v = vertexes[b.vertex[i]];
			moved |= Put(v.rc.x, ComputeBlendFixed(b.oldXY[i * 2], b.curXY[i * 2], smoothratio));
			moved |= Put(v.rc.y, ComputeBlendFixed(b.oldXY[i * 2 + 1], b.curXY[i * 2 + 1], smoothratio));
			off |= v.rc.x != b.curXY[i * 2] || v.rc.y != b.curXY[i * 2 + 1];
		}
		// [Doruk-Aksoy] The mesh bakes a polyobject's walls from these vertices only when its sides change, so a blend that moved them changes them, or every frame of a tic draws its first.
		if (moved) for (int sd : b.sides) sides[sd].rcShape++;
		if (off) away.push_back({ b.poly, ComputeBlendFixed(b.oldCX, b.curCX, smoothratio), ComputeBlendFixed(b.oldCY, b.curCY, smoothratio) });
	}
	BlendXFloors(planesMoved.data(), (int)planesMoved.size());
	BlendPolyBSPs(away);
}

// [rc4l] The seen bits the renderer sets on the live map between tics (ML_MAPPED, SECF_DRAWN), which no tic changes, taken as the copy's while a check compares.
int SectorChangeIgnoringSeen(sector_t &s)
{
	const auto saved = s.rc.MoreFlags;
	s.rc.MoreFlags = decltype(saved)((saved & ~SECF_DRAWN) | (s.MoreFlags & SECF_DRAWN));
	const int change = SectorChange(s);
	s.rc.MoreFlags = saved;
	return change;
}
int LineChangeIgnoringSeen(line_t &l)
{
	const auto saved = l.rc.flags;
	l.rc.flags = decltype(saved)((saved & ~ML_MAPPED) | (l.flags & ML_MAPPED));
	const int change = LineChange(l);
	l.rc.flags = saved;
	return change;
}

bool CopyCheckOn()
{
	return fua_copy_check;
}

void CheckBeforeViews()
{
	if (!fua_copy_check) return;
	// [rc4l] What a blend moves is held to it after the interpolations instead.
	std::vector<char> blendedSector(numsectors, 0), blendedSide(numsides, 0);
	for (const PlaneBlend &b : g_blends.planes) blendedSector[b.sector] = 1;
	for (const ScrollBlend &b : g_blends.scrolls) blendedSector[b.sector] = 1;
	for (const WallBlend &b : g_blends.walls) blendedSide[b.side] = 1;
	for (int i = 0; i < numsectors; i++)
	{
		g_before.checked++;
		if (blendedSector[i] || SectorChangeIgnoringSeen(sectors[i]) == 0) continue;
		if (zx::frame::ComputeOracleDiffer(g_before, 6))
			zx::frame::ComputeOracleNote(g_before, "  sector %d's %s is not the live sector's (MoreFlags %#x, Flags %#x apart)\n", i, SectorDiffers(sectors[i]),
				unsigned(sectors[i].rc.MoreFlags ^ sectors[i].MoreFlags), unsigned(sectors[i].rc.Flags ^ sectors[i].Flags));
	}
	for (int i = 0; i < numsides; i++)
	{
		g_before.checked++;
		if (blendedSide[i] || SideChange(sides[i]) == 0) continue;
		if (zx::frame::ComputeOracleDiffer(g_before, 6)) zx::frame::ComputeOracleNote(g_before, "  side %d's %s is not the live side's\n", i, SideDiffers(sides[i]));
	}
	for (int i = 0; i < numlines; i++)
	{
		g_before.checked++;
		if (LineChangeIgnoringSeen(lines[i]) != 0 && zx::frame::ComputeOracleDiffer(g_before, 6))
			zx::frame::ComputeOracleNote(g_before, "  line %d's %s is not the live line's (flags %#x apart)\n", i, LineDiffers(lines[i]), unsigned(lines[i].rc.flags ^ lines[i].flags));
	}
	// [rc4l] Each live actor against its record, in the order the fill took them, the list links being the fill's own.
	// [Kaori-Chani] Through WalkActors, so this walks exactly what the fill copies: a mirror
	// in STAT_INFO is in both or in neither, where a plain iterator would miss it.
	static std::vector<AActor *> live;
	WalkActors(live);
	ActorRecord fresh;
	int n = 0;
	for (AActor *a : live)
	{
		g_before.checked++;
		const char *why = "record";
		if (ComputeHoldsRecord(n, (int)g_actors.size()) && g_actors[n].who == a)
		{
			TakeActor(*a, fresh);
			fresh.nextInSector = g_actors[n].nextInSector;
			why = ActorDiffers(g_actors[n], fresh);
		}
		if (why != NULL && zx::frame::ComputeOracleDiffer(g_before, 6))
			zx::frame::ComputeOracleNote(g_before, "  actor %d (%s)'s %s is not the live actor's\n", n, a->GetClass()->TypeName.GetChars(), why);
		n++;
	}
	g_before.checked++;
	if (n != (int)g_actors.size() - g_extraRecords && zx::frame::ComputeOracleDiffer(g_before, 6))
		zx::frame::ComputeOracleNote(g_before, "  the copy holds %d actors and the game %d\n", (int)g_actors.size() - g_extraRecords, n);
	// [rc4l] Each player and view source against what the live game gives now.
	PlayerRecord freshPlayer;
	for (int i = 0; i < MAXPLAYERS; i++)
	{
		g_before.checked++;
		const char *differs = g_inGame[i] != playeringame[i] ? "presence" : NULL;
		if (differs == NULL && g_inGame[i])
		{
			TakePlayer(players[i], freshPlayer);
			differs = PlayerDiffers(g_players[i], freshPlayer);
		}
		if (differs != NULL && zx::frame::ComputeOracleDiffer(g_before, 6))
			zx::frame::ComputeOracleNote(g_before, "  player %d's %s is not the live player's\n", i, differs);
	}
	g_before.checked++;
	LevelRecord freshLevel;
	TakeLevel(freshLevel);
	if (const char *differs = LevelDiffers(g_level_, freshLevel))
		if (zx::frame::ComputeOracleDiffer(g_before, 6)) zx::frame::ComputeOracleNote(g_before, "  the level's %s is not the live level's\n", differs);
	for (const ViewSource &v : g_sources)
	{
		g_before.checked++;
		if (SameSource(v, TakeViewSource(v.record, (AActor *)const_cast<void *>(g_actors[v.record].who)))) continue;
		if (zx::frame::ComputeOracleDiffer(g_before, 6)) zx::frame::ComputeOracleNote(g_before, "  the view from record %d is not the live game's\n", v.record);
	}
}

void CheckAfterInterpolation()
{
	if (!fua_copy_check || !interpolator.didInterp) return;
	{
		int first = -1;
		const int off = XFloorPlanesOff(g_after.checked, first);
		for (int i = 0; i < off; i++)
			if (zx::frame::ComputeOracleDiffer(g_after, 6) && i == 0) zx::frame::ComputeOracleNote(g_after, "  sector %d's copied 3D floor planes are not the live ones\n", first);
	}
	for (const PlaneBlend &b : g_blends.planes)
	{
		const sector_t &s = sectors[b.sector];
		const int pos = b.ceiling ? sector_t::ceiling : sector_t::floor;
		g_after.checked++;
		if (Same(s.rc.GetSecPlane(pos), static_cast<const secplane_core_t &>(s.GetSecPlane(pos))) && Same(s.rc.planes[pos].TexZ, s.planes[pos].TexZ)) continue;
		if (zx::frame::ComputeOracleDiffer(g_after, 6)) zx::frame::ComputeOracleNote(g_after, "  sector %d's blended %s is not where the interpolation put it\n", b.sector, b.ceiling ? "ceiling" : "floor");
	}
	for (const ScrollBlend &b : g_blends.scrolls)
	{
		const sector_t &s = sectors[b.sector];
		const int pos = b.ceiling ? sector_t::ceiling : sector_t::floor;
		g_after.checked++;
		if (Same(s.rc.planes[pos].xform, s.planes[pos].xform)) continue;
		if (zx::frame::ComputeOracleDiffer(g_after, 6)) zx::frame::ComputeOracleNote(g_after, "  sector %d's blended scroll is not where the interpolation put it\n", b.sector);
	}
	for (const WallBlend &b : g_blends.walls)
	{
		g_after.checked++;
		if (Same(sides[b.side].rc.textures[b.part], sides[b.side].textures[b.part])) continue;
		if (zx::frame::ComputeOracleDiffer(g_after, 6)) zx::frame::ComputeOracleNote(g_after, "  side %d's blended scroll is not where the interpolation put it\n", b.side);
	}
	for (const PolyBlend &b : g_blends.polys)
		for (size_t i = 0; i < b.vertex.size(); i++)
		{
			g_after.checked++;
			if (VertexChange(vertexes[b.vertex[i]]) == 0) continue;
			if (zx::frame::ComputeOracleDiffer(g_after, 6)) zx::frame::ComputeOracleNote(g_after, "  vertex %d's blended place is not where the interpolation put it\n", b.vertex[i]);
		}
}

}} // namespace zx::gamecopy

// [rc4l] The seen bits the walks have set on the live map, which the automap, savegames and bots read, so a renderer that stops setting them shows here.
DIAG_ONLY_CCMD(fua_seen_count)
{
	int mapped = 0, drawn = 0;
	for (int i = 0; i < numlines; i++) if (lines[i].flags & ML_MAPPED) mapped++;
	for (int i = 0; i < numsectors; i++) if (sectors[i].MoreFlags & SECF_DRAWN) drawn++;
	Printf("seen: %d lines mapped, %d sectors drawn\n", mapped, drawn);
}

// [rc4l] What fua_copy_prescan_check found since the last report.
DIAG_ONLY_CCMD(fua_copy_prescan_report)
{
	using namespace zx::gamecopy;
	Printf("prescan: %d fills checked, %d with the actor list, %d missed, %d keeping the last fill's actor list\n%s", g_prescanCheck.checked, g_prescanListed,
		g_prescanCheck.differed, g_prescanKept, g_prescanCheck.firsts.c_str());
	zx::frame::ComputeOracleReset(g_prescanCheck);
	g_prescanListed = 0;
	g_prescanKept = 0;
}

// [rc4l] What fua_copy_check found since the last report: the copy against the live game before the views, and its blends against the interpolations.
DIAG_ONLY_CCMD(fua_copy_report)
{
	using namespace zx::gamecopy;
	Printf("copy before views: %d compared, %d differed\n%s", g_before.checked, g_before.differed, g_before.firsts.c_str());
	Printf("copy blends: %d compared, %d differed\n%s", g_after.checked, g_after.differed, g_after.firsts.c_str());
	zx::frame::ComputeOracleReset(g_before);
	zx::frame::ComputeOracleReset(g_after);
}

// [Doruk-Aksoy] Prints where each living monster stands and between which places the last copied tic draws it.
DIAG_ONLY_CCMD(fua_copy_monsters)
{
	Printf("copied tic %d\n", level.maptime);
	// [Doruk-Aksoy] A client's mirrors stand in STAT_INFO, which the walk of every list passes by.
	for (const int list : { MAX_STATNUM + 1, (int)STAT_INFO })
	for (TThinkerIterator<AActor> it(list); const AActor *actor = it.Next(); )
	{
		const zx::gamecopy::ActorRecord *r = (actor->flags3 & MF3_ISMONSTER) && actor->health > 0 ? zx::gamecopy::RecordOf(actor) : NULL;
		if (r != NULL)
			Printf("copied %u %s at %.3f %.3f %.3f from %.3f %.3f %.3f to %.3f %.3f %.3f facing %.2f from %.2f to %.2f frame %d rolled %.2f\n", r->id, actor->GetClass()->TypeName.GetChars(),
				FIXED2DBL(actor->x), FIXED2DBL(actor->y), FIXED2DBL(actor->z), FIXED2DBL(r->PrevX), FIXED2DBL(r->PrevY), FIXED2DBL(r->PrevZ),
				FIXED2DBL(r->x), FIXED2DBL(r->y), FIXED2DBL(r->z), ANGLE2DBL(actor->angle), ANGLE2DBL(r->PrevAngle), ANGLE2DBL(r->angle), actor->frame, ANGLE2DBL(r->roll));
	}
}
