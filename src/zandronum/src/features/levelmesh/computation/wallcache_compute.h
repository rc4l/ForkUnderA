// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Wall geometry caching (plan phase P2b) -- the rule deciding when a seg's generated wall
// geometry can be reused instead of regenerated.
//
// GLWall::Process runs per visible wall per frame: plane evaluations at both vertices, texture
// lookups, pegging arithmetic, then a GLWall copied into a draw list. On Sunder MAP10 that is 8251
// walls a frame for a level whose topology never changes. Level topology being immutable at runtime
// (only positions, materials and transforms move) is exactly what makes the output reusable.
//
// This header holds the validity rule and nothing else, because the rule is where the bugs live: too
// strict and the cache never hits, too loose and walls render with last frame's heights after a door
// opens. Every input is a value the caller samples from the seg's own sectors, so the decision is
// pure and testable without an engine.

#ifndef ZX_WALLCACHE_COMPUTE_H
#define ZX_WALLCACHE_COMPUTE_H

#include <stdint.h>

namespace zx { namespace levelmesh {

// What a cached seg was generated against.
//
// Three version counters, not a content hash. The first version of this hashed ~18 fields including
// twelve int64 multiplies over the side's texture offsets, and measured (via `stat rendertimes`) to
// cost about as much as the GLWall::Process it was meant to avoid -- 0.979 ms of wall setup against
// a stamp of roughly the same size, which is why the cache came out neutral. The engine now bumps
// sector_t::fua_dirty and side_t::fua_dirty at the few places that mutate anything a wall is
// generated from, so validity is three integer compares.
struct WallCacheStamp
{
	int frontDirty;
	int backDirty;   // 0 when one-sided
	int sideDirty;
};

// Are these two stamps the same generation input?
bool ComputeStampsEqual(const WallCacheStamp &a, const WallCacheStamp &b);

// Reasons a seg can never be cached, independent of what changed this frame. Kept separate from the
// stamp because these are properties of the seg, checked once, not per-frame comparisons.
struct WallCacheEligibility
{
	bool isPolyobject;       // polyobject vertices move in place every tic
	bool hasHeightsec;       // gl_FakeFlat substitutes a different sector depending on the viewpoint
	bool hasFFloors;         // 3D floors rebuild every frame for moving sectors (see plan P2a)
	bool producesPortal;     // sky/mirror/horizon/stack walls route to the portal manager, not a list
	bool inArea;             // the seg's area resolution is view-dependent (in_area == area_default)
};

// May this seg's geometry be cached at all?
bool ComputeIsCacheable(const WallCacheEligibility &e);

// Whether a cached entry may be reused: it must be eligible, previously filled, and stamp-identical.
bool ComputeCanReuse(const WallCacheEligibility &e, bool haveCached,
                     const WallCacheStamp &cached, const WallCacheStamp &current);

// [rc4l] Line_Mirror's number in actionspecials.h.
enum { kLineMirror = 182 };

// [rc4l] Whether a seg's face is a mirror GL draws instead of its wall, as GLWall::DoMidTexture decides: a one-sided Line_Mirror while r_mirrors is on.
bool ComputeIsMirrorWall(int lineSpecial, bool oneSided, bool mirrorsOn);

// [rc4l] gl_wall.h's RENDERWALL_ numbers that GL draws in its solid pass, checked against the enum in wallcache.cpp.
enum { kRenderWallTop = 1, kRenderWallM1S = 2, kRenderWallBottom = 4, kRenderWallMirrorSurface = 12 };

// [rc4l] Whether GL draws a wall of this type in its solid pass, where nothing is alpha-tested and a see-through texel shows its own colour (passflag 1 in GLWall::PutWall).
bool ComputeWallPlainPass(int renderWallType);

// [rc4l] Whether a setter counter moved since it was last seen, taking its new value so it reads unchanged until it moves again.
bool ComputeTakeChange(int &seen, int now);

// [MGOOOOOO] What a bake shows of one plane besides its height and flat: its own light and flags, its translucency and reflection, and its glow.
struct PlaneLook
{
	int light = 0, flags = 0;
	long long alpha = 0;
	float reflection = 0.f;
	unsigned glowColor = 0;
	float glowHeight = 0.f;
};

// [rc4l] What a sector's bake shows of it: its light, both plane heights, both flat textures, and the colormap a script can recolour it with.
struct SectorLook
{
	int light;
	long long floorD, ceilD;
	int floorPic, ceilPic;
	const void *colormap;
	int fogDensity;   // [Doruk-Aksoy] the sector's own fog density
	PlaneLook eachPlane[2];   // [MGOOOOOO] the rest of its floor's look and its ceiling's
};

// [rc4l] What a dirty sector's bake needs, mildest first: nothing, a relight for a new light or colour, a re-bake for new flat textures, a re-bake for a moved plane.
// [MGOOOOOO] A plane's new light, flags, translucency or reflection asks for a relight, which bakes its flats again, and a new glow for a re-bake, which alone notes the planes a lifted wall measures it from.
enum { kSectorSame, kSectorRelit, kSectorRetextured, kSectorMoved };
int ComputeSectorRebake(const SectorLook &before, const SectorLook &now);

// [Doruk-Aksoy] A seg's or sector's last bake in an invalidation pass (0 is none): the pass, whether it re-derived rather than only re-lit, and the last pass that lifted it.
struct PassBake { unsigned pass = 0; bool derived = false; unsigned liftedPass = 0; };

// [Doruk-Aksoy] Whether an ask in pass bakes, noting it: not when this pass already re-derived it, or re-lit it and this ask only re-lights, since the copy holds still through a pass.
bool ComputeBakeInPass(PassBake &last, unsigned pass, bool derive);
// [Doruk-Aksoy] Whether pass already re-derived a seg or sector, which a lift then leaves alone.
bool ComputeDerivedInPass(const PassBake &last, unsigned pass);
// [Doruk-Aksoy] Whether pass already lifted a seg, which the next moved sector it borders then need not, while a relight or a re-derive still bakes it.
bool ComputeLiftedInPass(const PassBake &last, unsigned pass);
// [Doruk-Aksoy] Whether a sector's planes moved and nothing else about it changed, which lets its walls lift instead of baking again.
bool ComputeSectorOnlyMoved(const SectorLook &before, const SectorLook &now);

// [rc4l] A sidedef as its walls were last baked: per part (top, mid, bottom) the texture and its offsets and scales, and the side's own light and flags.
struct SideLook
{
	int tex[3];
	long long xoff[3], yoff[3], xscale[3], yscale[3];
	int light, flags;
};

// [rc4l] What a dirty sidedef's walls need: nothing, a scroll applied to the pieces they have, or a bake.
enum SideChange { kSideSame, kSideScrolled, kSideRebuild };
SideChange ComputeSideChange(const SideLook &baked, const SideLook &now);

// [rc4l] The largest texture shift a scroll carries before the walls are baked again with it in their vertices, so a float never loses the texel.
const float kMaxScrollShift = 256.f;
bool ComputeScrollInRange(float du, float dv);

// [rc4l] The parts of a wall the bake builds, in its slot order.
enum { kPartUpper, kPartLower, kPartMiddle, kWallParts };

// [rc4l] The kind of wall piece (RENDERWALL_*) part `part` is drawn as: a two-sided line's middle blends (M2S), a one-sided one's does not (M1S); RENDERWALL_NONE for no such part.
int ComputePartRenderType(int part, bool twoSided);

// [Doruk-Aksoy] A sidedef's parts as side_t numbers them (top, mid, bottom), whose UDMF light_<part> lights a wall piece.
enum { kSideTop, kSideMid, kSideBottom, kSideParts };

// [Doruk-Aksoy] The sidedef part wall part `part` takes its light from, as UZDoom's GLWall::Process passes it.
int ComputeWallPartSide(int part);

// [Doruk-Aksoy] The sidedef part a bake slot's piece reads: a part's bands that part, and a 3D floor's face (slot ffSlot0 on) ffSide, the upper for its light as UZDoom lights DoFFloorBlocks and the middle for its colours as RenderTexturedWall's renderwalltotier.
int ComputeSlotSide(int slot, int bandsPerPart, int ffSlot0, int ffSide = kSideTop);

}} // namespace zx::levelmesh

#endif // ZX_WALLCACHE_COMPUTE_H
