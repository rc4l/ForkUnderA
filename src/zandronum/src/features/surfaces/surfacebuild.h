// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

// [rc4l] Build a wall surface from the MAP, and put it in the mesh.
//
// features/surfaces has been able to work out what a sidedef looks like for a while, and until now
// the only thing that read the answer was the scorer. That made the derivation a claim: three
// ladders said it agreed with GL on between 79% and 100% of pieces depending on which question was
// asked, and nothing in the renderer was any different for it.
//
// This is the first piece of it that is load-bearing. It derives the two things the ladders actually
// measure -- the vertical SPAN of a wall part, and where the picture sits on it -- and hands them to
// the bake in place of what GLWall computed. Everything else about the piece still comes from the
// capture, deliberately:
//
//   - the HORIZONTAL coordinate depends on how a seg sits along its linedef, which is bookkeeping
//     the derivation does not model and no ladder measures. Deriving it would be guessing, and
//     guessing at alignment is what cost two days.
//   - the shading comes from CaptureShading, which is Phase 2b's last item and deliberately last:
//     it is the part where a second implementation drifted before.
//
// So a wall drawn this way is GL's wall with the derivation's heights and its texture's vertical
// position. That is a small enough step that the existing ladders predict exactly what should
// change, which is the point: if the picture moves anywhere the ladders said it would not, the
// derivation is wrong in a way nobody had measured.

#ifndef ZX_SURFACES_SURFACEBUILD_H
#define ZX_SURFACES_SURFACEBUILD_H

struct seg_t;
struct FDynamicColormap;
struct FColormap;
struct sector_t;
struct side_t;

namespace zx { namespace surfaces {

// The vertical half of a wall, derived: the span at each end and the texture coordinate that goes
// with it. Horizontal coordinates are not answered here -- see the note above.
struct DerivedWallSpan
{
	float ztop[2];      // at the seg's v1 and v2
	float zbottom[2];
	float vTop[2];      // texture v at those tops
	float vBottom[2];
	// [rc4l] The horizontal coordinate, at the same two ends.
	//
	// Derivable exactly, and it took reading GLWall::Process to see why: an ordinary wall is drawn
	// over the whole LINEDEF with fracleft 0 and fracright 1, not per seg. So the left edge is the
	// sidedef's x offset and the right edge is that plus the line's texel length, with no
	// seg-along-line bookkeeping involved at all. A polyobject is drawn per seg, so it takes its seg's share.
	float uLeft, uRight;
	// [rc4l] Where the two ends sit along the linedef, 0 its first vertex in side order and 1 its second, as GLWall's glseg.fracleft and fracright.
	float fracLeft, fracRight;
	// [rc4l] The two ends in world space, taken from the LINEDEF and ordered by which side this
	// sidedef is -- which is how GLWall::Process orders them, and getting it backwards mirrors every
	// texture on that wall.
	float x1, y1, x2, y2;
	// [rc4l] What to draw it with -- the sidedef's texture, or the sector's flat where GL falls back
	// to that on a sloped step. An FMaterial*, kept as void* so this header stays free of the
	// texture system.
	const void *material;
	// Its own height, which the two-sided middle needs and the batcher wants for animation.
	const void *baseTex;
	bool  valid;
	// [rc4l] A step with no texture that GL floods with the back plane: its height, the six numbers mapping it to texture space, and the sector whose light it takes.
	bool  flood;
	bool  floodCeiling;
	float floodZ;
	float floodUV[6];
	const sector_t *floodSector;
	// [Doruk-Aksoy] Where the texture hangs from, its height and row offset, and whether the bake took whole textures off v or shifted it as a canvas, so a lift can place v as a bake would.
	float texTop, texHeight, rowOffset;
	bool  vShifted, canvas;

	DerivedWallSpan() : uLeft(0.f), uRight(0.f), fracLeft(0.f), fracRight(1.f),
		x1(0.f), y1(0.f), x2(0.f), y2(0.f), material(0), baseTex(0), valid(false),
		flood(false), floodCeiling(false), floodZ(0.f), floodSector(0),
		texTop(0.f), texHeight(0.f), rowOffset(0.f), vShifted(false), canvas(false)
	{
		for (int i = 0; i < 6; i++) floodUV[i] = 0.f;
		ztop[0] = ztop[1] = zbottom[0] = zbottom[1] = 0.f;
		vTop[0] = vTop[1] = vBottom[0] = vBottom[1] = 0.f;
	}
};

// [rc4l] The three shading INPUTS for a wall, derived from the map.
//
// Worth being precise about what this is and is not. The shading itself was never implemented twice:
// CaptureShading calls the engine's own gl_SetColor and gl_SetFog and reads the answer back out of
// FRenderState, which is exactly what stopped a second implementation drifting. What came from GLWall
// was the three INPUTS to it -- the light level after fake contrast, the relative light, and the
// colormap -- and those are sector and sidedef data.
//
// So deriving this adds no second opinion about lighting. It removes the last reason a wall's
// appearance needs GL to have walked the BSP first.
struct DerivedWallLight
{
	int       lightLevel;
	int       relLight;
	bool      valid;
	DerivedWallLight() : lightLevel(0), relLight(0), valid(false) {}
};

// [Doruk-Aksoy] The sector a polyobject wall stands in at the copy's vertices, or NULL for a wall of no polyobject or one off the map.
sector_t *PolyWallHost(const seg_t *seg);
// [Doruk-Aksoy] The sectors a wall is drawn between, as UZDoom's AddLine hands them to Process: a polyobject's are the sector it stands in (its back only when it has one), and a one-sided line portal's back its far sector.
sector_t *WallFront(const seg_t *seg);
sector_t *WallBack(const seg_t *seg);

// [Doruk-Aksoy] Whether seg is a line portal's window (ComputeWallShowsLinePortal), by its line's copy.
bool IsPortalWindow(const seg_t *seg);
// [Doruk-Aksoy] The destination's front sector when a one-sided window at seg stands against it (ComputeWindowTakesFarSector), else NULL.
sector_t *PortalFarSector(const seg_t *seg);
// [Doruk-Aksoy] The window at seg's four corners in mesh space (x, z-up, y), bottom then top at the line's v1 and top then bottom at its v2, or false when it shows nothing or is shut.
bool BuildPortalWindow(const seg_t *seg, float corners[4][3]);
// [Doruk-Aksoy] Whether any of a side's three parts has a texture.
bool SideHasTexture(const side_t *side);

// [rc4l] Fills in the light and the colormap that goes with it, or false for a seg with a 3D floor light list, which splits a wall into bands and is the capture's business.
// [Doruk-Aksoy] The colormap carries the wall's own sector's fog density, which a height transfer's control sector does not replace, as in UZDoom.
// [Doruk-Aksoy] One light per sidedef part (out[side_t::top], mid, bottom), each with its UDMF light_<part> applied.
bool BuildDerivedWallLights(const seg_t *seg, DerivedWallLight out[3], FColormap &colormap);

// renderType is a RENDERWALL_* value. Answers only for the three ordinary sidedef parts; anything
// else -- a 3D floor face, a sky, a horizon -- returns false and keeps whatever the capture made.
// [rc4l] A line mirror's face answers only with `mirrorFace`, for the decals stuck to it, since the mirror pass draws the face itself.
bool BuildDerivedWallSpan(const seg_t *seg, int renderType, DerivedWallSpan &out, bool mirrorFace = false);

// [Doruk-Aksoy] Where a part's texture hangs from now, as BuildDerivedWallSpan places it for a texture texHeight high at rowOffset; false when the part needs a back sector it has not.
bool WallTextureTopNow(const seg_t *seg, int renderType, float texHeight, float rowOffset, float &texTop);
// [Doruk-Aksoy] A wall's front floor, front ceiling, back floor and back ceiling at its line's first end, as BuildDerivedWallSpan reads them (a one-sided wall's back as its front).
void WallPlaneHeights(const seg_t *seg, float h[4]);

// How many pieces the bake derived, and how many fell back, since the level loaded. A coverage
// figure rather than a pass: this gets finished by moving the largest remaining category across, and
// the number is what says which category that is.
void GetDeriveStats(int &derived, int &fellBack);
void ResetDeriveStats();
void NoteDeriveFallback();
// [rc4l] Why the fallbacks fell back, so the next category to build is a number rather than a hunch.
void GetDeriveFallbacks(int &twoSidedMiddle, int &special, int &noTexture, int &noSpan);

}} // namespace zx::surfaces

#endif
