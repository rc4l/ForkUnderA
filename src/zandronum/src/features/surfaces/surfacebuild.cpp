// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "doomtype.h"
#include "features/gamecopy/level.h"   // [rc4l] the level as the render copy holds it
#include "r_defs.h"
#include "r_state.h"
#include "r_sky.h"   // skyflatnum, for the lower texture's sky reference
#include "g_level.h"   // level.flags, for the fog test GLWall::Process makes
#include "features/surfaces/planeuv.h"   // [rc4l] PlaneUVFor
#include "features/fakeflat/fakeflat.h"   // [rc4l] TransferSector
#include "features/rendersettings/rendersettings.h"   // [rc4l] the render settings it reads

#include "textures/textures.h"
#include "features/materials/materials.h"
#include "features/surfaces/sectorplane.h"   // [rc4l] GLSectorPlane
#include "features/materials/computation/texcoord_compute.h"
#include "features/surfaces/walltypes.h"   // [rc4l] RENDERWALL_*

#include <math.h>

#include "features/surfaces/surfacebuild.h"
#include "features/surfaces/computation/wallgeom_compute.h"
#include "features/surfaces/computation/walluv_compute.h"
#include "features/surfaces/computation/gapfill_compute.h"
#include "features/levelmesh/computation/flatmesh_compute.h"
#include "p_3dfloors.h"   // F3DFloor, for the FF_FIX abuse GL will not flood over
#include "features/horizon/computation/horizon_compute.h"
#include "features/levelmesh/computation/wallcache_compute.h"   // [rc4l] ComputeIsMirrorWall
#include "features/surfaces/computation/polywallhost_compute.h"
#include "features/portals/computation/portals_compute.h"   // [Doruk-Aksoy] ComputeWallShowsPortal
#include "features/portals/computation/portaleye_compute.h"   // [Doruk-Aksoy] ComputePortalZShift
#include "r_utility.h"   // [Doruk-Aksoy] R_PointInSubsector

// [rc4l] GL's CheckTexturePosition in the derivation, a switch so it stays a measurement: it took dbab04's clamping faults from 75 to 0.
CVAR(Bool, fua_surface_vshift, true, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)
EXTERN_CVAR(Bool, r_mirrors)

namespace zx { namespace surfaces {

namespace {

int g_derived = 0, g_fellBack = 0;
// [rc4l] WHY a piece fell back, because "1073 fell back" does not say what to build next.
int g_fbMiddle = 0, g_fbSpecial = 0, g_fbNoTexture = 0, g_fbNoSpan = 0;

// [Doruk-Aksoy] What a floor- or ceiling-aligned one-sided window raises its far sector's heights by to meet its own, 0 for any other wall.
float FarSectorRise(const seg_t *seg)
{
	const sector_t *back = PortalFarSector(seg);
	if (back == NULL) return 0.f;
	const sector_t *front = WallFront(seg);
	return -float(zx::portaltable::ComputePortalZShift(seg->linedef->rc.portalalign, FIXED2DBL(-front->rc.floorplane.d), FIXED2DBL(front->rc.ceilingplane.d),
		FIXED2DBL(-back->rc.floorplane.d), FIXED2DBL(back->rc.ceilingplane.d)));
}

// [rc4l] The sector heights AT A POINT, not at the seg's midpoint.
//
// The scorer reads them at the midpoint because it compares one number per piece and a slope has no
// single height. A surface that is going to be DRAWN needs both ends, or every sloped wall in the
// level comes out flat -- and it comes out flat quietly, since the midpoint is the average and the
// error is zero exactly where anyone would think to check.
void HeightsAt(const seg_t *seg, fixed_t x, fixed_t y, WallHeights &out)
{
	// [rc4l] Both sides as GL's Process takes them, a height transfer's by its view area (gl_FakeFlat), while the texture keeps the real sectors' pegging.
	sector_t fs, bs;
	const sector_t *front = zx::fakeflat::TransferSector(WallFront(seg), &fs, false);
	const sector_t *back = zx::fakeflat::TransferSector(WallBack(seg), &bs, true);
	out.frontFloor   = FIXED2FLOAT(front->rc.floorplane.ZatPoint(x, y));
	out.frontCeiling = FIXED2FLOAT(front->rc.ceilingplane.ZatPoint(x, y));
	out.twoSided = (back != NULL);
	out.drawFullHeight = (seg->linedef->flags2 & ML2_DRAWFULLHEIGHT) != 0;	// [Doruk-Aksoy] features/udmf-keys
	out.frontCeilingSky = front->rc.GetTexture(sector_t::ceiling) == skyflatnum;
	out.frontFloorSky   = front->rc.GetTexture(sector_t::floor)   == skyflatnum;
	if (back != NULL)
	{
		const float rise = FarSectorRise(seg);
		out.backFloor   = FIXED2FLOAT(back->rc.floorplane.ZatPoint(x, y)) + rise;
		out.backCeiling = FIXED2FLOAT(back->rc.ceilingplane.ZatPoint(x, y)) + rise;
		out.backCeilingSky = back->rc.GetTexture(sector_t::ceiling) == skyflatnum;
		out.backFloorSky   = back->rc.GetTexture(sector_t::floor)   == skyflatnum;
	}
	else
	{
		out.backFloor = out.frontFloor;
		out.backCeiling = out.frontCeiling;
		out.backCeilingSky = out.frontCeilingSky;
		out.backFloorSky   = out.frontFloorSky;
	}
}

// GL's own test for "the sidedef carries a texture here": missing and TEX_Null both mean no.
bool NonNullTexture(FTextureID id)
{
	FTexture *t = TexMan(id);
	return t != NULL && t->UseType != FTexture::TEX_Null;
}

// The part this render type is, and which sidedef texture slot it uses.
bool PartOf(int renderType, int &texpos)
{
	switch (renderType)
	{
	case RENDERWALL_TOP:    texpos = side_t::top; return true;
	case RENDERWALL_BOTTOM: texpos = side_t::bottom; return true;
	case RENDERWALL_M1S:
	case RENDERWALL_M2S:
	case RENDERWALL_M2SNF: texpos = side_t::mid; return true;
	default: return false;
	}
}

// [rc4l] The vertical span this part occupies, from the map.
// [rc4l] The span of a part at BOTH ends, because two of the three clamps are two-ended.
//
// The numbers come back whether or not the part has area at either end. A sloped wall can exist at
// one end and not the other, and GL draws it if EITHER end has area -- `if (topleft<=bottomleft &&
// topright<=bottomright) return;` is the whole of its test. Requiring both ends is what left 133
// uppers and lowers on dbab04, the map with 337 sloped pieces, unaccounted for: every one of them a
// wall that pinches out at one end.
bool SpanBothEnds(int renderType, const WallHeights &h1, const WallHeights &h2,
	float *top, float *bottom)
{
	WallPart p1, p2;
	switch (renderType)
	{
	case RENDERWALL_TOP:    ComputeUpperSpan(h1, h2, p1, p2); break;
	case RENDERWALL_BOTTOM: ComputeLowerSpan(h1, h2, p1, p2); break;
	case RENDERWALL_M1S:    p1 = ComputeMiddlePart(h1); p2 = ComputeMiddlePart(h2); break;
	default: return false;   // the two-sided middle is answered inline, against texture Z
	}
	top[0] = p1.top; bottom[0] = p1.bottom;
	top[1] = p2.top; bottom[1] = p2.bottom;
	return true;
}

} // namespace

void GetDeriveStats(int &derived, int &fellBack) { derived = g_derived; fellBack = g_fellBack; }
void GetDeriveFallbacks(int &twoSidedMiddle, int &special, int &noTexture, int &noSpan)
{
	twoSidedMiddle = g_fbMiddle; special = g_fbSpecial; noTexture = g_fbNoTexture;
	noSpan = g_fbNoSpan;
}
void ResetDeriveStats()
{
	g_derived = g_fellBack = 0;
	g_fbMiddle = g_fbSpecial = g_fbNoTexture = g_fbNoSpan = 0;
}
void NoteDeriveFallback() { g_fellBack++; }

sector_t *PolyWallHost(const seg_t *seg)
{
	if (seg == NULL || seg->sidedef == NULL || seg->linedef == NULL || !(seg->sidedef->rc.Flags & WALLF_POLYOBJ)) return NULL;
	const vertex_t *a = seg->linedef->v1, *b = seg->linedef->v2;
	if (seg->sidedef != seg->linedef->sidedef[0]) { a = seg->linedef->v2; b = seg->linedef->v1; }
	float px, py;
	ComputePolyWallProbe(FIXED2FLOAT(a->rc.x), FIXED2FLOAT(a->rc.y), FIXED2FLOAT(b->rc.x), FIXED2FLOAT(b->rc.y), px, py);   // [Doruk-Aksoy] the copy's, which a polyobject's blend moves
	const subsector_t *sub = R_PointInSubsector(FLOAT2FIXED(px), FLOAT2FIXED(py));
	return sub != NULL ? sub->sector : NULL;
}

sector_t *WallFront(const seg_t *seg)
{
	sector_t *host = PolyWallHost(seg);
	return host != NULL ? host : seg->frontsector;
}

sector_t *WallBack(const seg_t *seg)
{
	if (seg->backsector == NULL) return PortalFarSector(seg);
	sector_t *host = PolyWallHost(seg);
	return host != NULL ? host : seg->backsector;
}

bool IsPortalWindow(const seg_t *seg)
{
	const line_t *l = seg->linedef;
	return zx::portaltable::ComputeWallShowsLinePortal(l->rc.special, seg->sidedef == l->sidedef[0], l->rc.portaldest);
}

static bool Sloped(const sector_t *s)
{
	return (s->rc.floorplane.a | s->rc.floorplane.b | s->rc.ceilingplane.a | s->rc.ceilingplane.b) != 0;
}

sector_t *PortalFarSector(const seg_t *seg)
{
	if (!IsPortalWindow(seg)) return NULL;
	sector_t *back = lines[seg->linedef->rc.portaldest].frontsector;
	return zx::portaltable::ComputeWindowTakesFarSector(seg->backsector != NULL, Sloped(WallFront(seg)), Sloped(back)) ? back : NULL;
}

bool BuildPortalWindow(const seg_t *seg, float corners[4][3])
{
	if (!IsPortalWindow(seg)) return false;
	const vertex_t *ends[2] = { seg->linedef->v1, seg->linedef->v2 };
	WallHeights h[2];
	for (int e = 0; e < 2; e++) HeightsAt(seg, ends[e]->rc.x, ends[e]->rc.y, h[e]);
	float top[2], bottom[2];
	if (!ComputePortalWindow(h[0], h[1], top, bottom)) return false;
	WallPinch pinch;
	ComputeWallPinch(top, bottom, pinch);
	const float x1 = FIXED2FLOAT(ends[0]->rc.x), y1 = FIXED2FLOAT(ends[0]->rc.y);
	const float dx = FIXED2FLOAT(ends[1]->rc.x) - x1, dy = FIXED2FLOAT(ends[1]->rc.y) - y1;
	const float frac[2] = { pinch.fracLeft, pinch.fracRight };
	for (int k = 0; k < 4; k++)
	{
		const int e = k / 2;
		corners[k][0] = x1 + frac[e] * dx;
		corners[k][1] = (k == 0 || k == 3) ? pinch.zbottom[e] : pinch.ztop[e];
		corners[k][2] = y1 + frac[e] * dy;
	}
	return true;
}

bool SideHasTexture(const side_t *side)
{
	return NonNullTexture(side->rc.GetTexture(side_t::top)) || NonNullTexture(side->rc.GetTexture(side_t::mid)) || NonNullTexture(side->rc.GetTexture(side_t::bottom));
}

// [Doruk-Aksoy] uzdoom@a8e7a7c9c9f6cd372a32ff5cf45ca6b55b24a73d HWWall::Process realfront/realback: the sectors a side's textures are pegged to, a two-sided polyobject line's own at any height it stands over, which its 3D middle is solid at.
static const sector_t *AlignSector(const seg_t *seg, bool back)
{
	const bool own = ComputePegsToOwnSectors((seg->sidedef->rc.Flags & WALLF_POLYOBJ) != 0, seg->backsector != NULL);
	const sector_t *s = back ? (own ? seg->backsector : WallBack(seg)) : (own ? seg->frontsector : WallFront(seg));
	return s != NULL ? &sectors[s->sectornum] : NULL;
}

bool BuildDerivedWallLights(const seg_t *seg, DerivedWallLight out[3], FColormap &colormap)
{
	if (seg == NULL || seg->sidedef == NULL || seg->frontsector == NULL) return false;
	// [rc4l] A height transfer's front lights its walls as gl_FakeFlat gives it for the view area: under a lake, the control sector's light and colour.
	sector_t transfer;
	const sector_t *front = zx::fakeflat::TransferSector(WallFront(seg), &transfer, false);
	// [rc4l] A sector with a 3D floor light list does not have ONE light level -- and that is now the
	// CALLER's problem rather than a reason to refuse.
	//
	// SplitWall cuts the wall at each band and gives every fragment that band's light and colormap.
	// This used to decline the sector outright, which was honest and had a cost nobody had measured:
	// the seg was handed back to a capture that no longer exists, so those walls were not there.
	//
	// What comes back here is the wall's OWN light -- band zero, which SplitWall also leaves alone.
	// The bands below it are the caller's to apply, from wallbands_compute.

	if (front->rc.ColorMap == NULL) return false;
	colormap.FromSector(front->rc);
	// Transcribed from GLWall::Process, which is the only place this is written down. gl_ClampLight
	// and GetLightLevel are the engine's; the shape of the rellight clamp is not obvious and is not
	// re-derived here on purpose.
	const int orglightlevel = gl_ClampLight(front->rc.lightlevel);
	const bool foggy = (!gl_isBlack(front->rc.ColorMap->Fade) || (zx::gamecopy::Level().flags & LEVEL_HASFADETABLE));
	// [Doruk-Aksoy] A side with no part light of its own lights every part alike, so only the first is worked out.
	const int parts = seg->sidedef->HasPartLight() ? 3 : 1;
	for (int which = 0; which < parts; which++)
	{
		int rel = 0;
		DerivedWallLight &part = out[which];
		part.lightLevel = gl_ClampLight(seg->sidedef->GetRcLightLevel(foggy, orglightlevel, which, false, &rel));
		if (orglightlevel >= 253)                    part.relLight = 0;   // fake contrast is invisible here
		else if (part.lightLevel - rel > 256)        part.relLight = 256 - part.lightLevel + rel;
		else                                         part.relLight = rel;
		part.valid = true;
	}
	for (int which = parts; which < 3; which++) out[which] = out[0];
	return true;
}

// [rc4l] The ORIGINAL sectors, which is what GL aligns against.
//
// GLWall::Process works from realfront/realback -- &sectors[sectornum] -- and not from the
// sectors it was handed, because those can be the substituted copies a fake floor or a
// transfer-heights sector puts in their place. Their PLANES agree; their texture Z does not have
// to, and texture Z is the whole of alignment.
bool WallTextureTopNow(const seg_t *seg, int renderType, float th, float rowOfs, float &texTop)
{
	const sector_t *rf = AlignSector(seg, false), *rb = AlignSector(seg, true);
	const int lineFlags = seg->linedef->rc.flags;
	const bool twoSidedMid = (renderType == RENDERWALL_M2S || renderType == RENDERWALL_M2SNF);

	bool pegged = false;
	float refCeil = 0.f, refFloor = 0.f, vOffset = 0.f;
	if (renderType == RENDERWALL_TOP)
	{
		if (rb == NULL) return false;
		pegged = (lineFlags & ML_DONTPEGTOP) == 0;
		refCeil = FIXED2FLOAT(rf->rc.GetPlaneTexZ(sector_t::ceiling));
		refFloor = FIXED2FLOAT(rb->rc.GetPlaneTexZ(sector_t::ceiling)) + FarSectorRise(seg);
	}
	else if (renderType == RENDERWALL_BOTTOM)
	{
		if (rb == NULL) return false;
		pegged = (lineFlags & ML_DONTPEGBOTTOM) != 0;
		refCeil = FIXED2FLOAT(rb->rc.GetPlaneTexZ(sector_t::floor)) + FarSectorRise(seg);
		refFloor = FIXED2FLOAT(rf->rc.GetPlaneTexZ(sector_t::floor));
		// [rc4l] The lower texture's extra term, which no other part has: a pegged lower continues
		// the picture down from the wall above it, so its reference reaches to the front sector's
		// ceiling -- and under sky on both sides, to the back sector's.
		const bool bothSky = rf->rc.GetTexture(sector_t::ceiling) == skyflatnum &&
			rb->rc.GetTexture(sector_t::ceiling) == skyflatnum;
		vOffset = FIXED2FLOAT(rf->rc.GetPlaneTexZ(sector_t::floor) -
			(bothSky ? rb->rc.GetPlaneTexZ(sector_t::ceiling) : rf->rc.GetPlaneTexZ(sector_t::ceiling))) - (bothSky ? FarSectorRise(seg) : 0.f);
	}
	else if (twoSidedMid)
	{
		// [rc4l] A two-sided middle is not pegged the way the other parts are: DoMidTexture places it
		// directly, from the higher floor upward when unpegged-bottom and from the lower ceiling
		// downward otherwise, and clips it to the opening. It writes a texturebottom/texturetop pair
		// rather than going through DoTexture at all.
		pegged = false;
		if (lineFlags & ML_DONTPEGBOTTOM)
		{
			const float bottomRef = FIXED2FLOAT(MAX(rf->rc.GetPlaneTexZ(sector_t::floor),
				rb->rc.GetPlaneTexZ(sector_t::floor)));
			refCeil = bottomRef + th;
			refFloor = bottomRef;
		}
		else
		{
			refCeil = FIXED2FLOAT(MIN(rf->rc.GetPlaneTexZ(sector_t::ceiling),
				rb->rc.GetPlaneTexZ(sector_t::ceiling)));
			refFloor = refCeil - th;
		}
	}
	else   // one-sided middle
	{
		pegged = (lineFlags & ML_DONTPEGBOTTOM) != 0;
		refCeil = FIXED2FLOAT(rf->rc.GetPlaneTexZ(sector_t::ceiling));
		refFloor = FIXED2FLOAT(rf->rc.GetPlaneTexZ(sector_t::floor));
	}
	texTop = ComputeTextureTop(refCeil, refFloor, th, pegged, rowOfs, vOffset);
	return true;
}

void WallPlaneHeights(const seg_t *seg, float h[4])
{
	const vertex_t *lv1 = seg->linedef->v1;
	if (seg->sidedef != seg->linedef->sidedef[0]) lv1 = seg->linedef->v2;
	WallHeights w;
	HeightsAt(seg, lv1->rc.x, lv1->rc.y, w);
	h[0] = w.frontFloor; h[1] = w.frontCeiling; h[2] = w.backFloor; h[3] = w.backCeiling;
}

bool BuildDerivedWallSpan(const seg_t *seg, int renderType, DerivedWallSpan &out, bool mirrorFace)
{
	if (seg == NULL || seg->sidedef == NULL || seg->linedef == NULL ||
	    seg->frontsector == NULL) return false;
	// [rc4l] A horizon line has no wall parts: GLWall::Process hands it to DoHorizon and returns.
	if (zx::horizon::ComputeIsHorizonLine(seg->linedef->rc.special)) return false;
	// [rc4l] Nor has a mirror: GLWall::DoMidTexture makes its face RENDERWALL_MIRROR, which the backend's mirror pass draws.
	if (!mirrorFace && renderType == RENDERWALL_M1S && zx::levelmesh::ComputeIsMirrorWall(seg->linedef->rc.special, true, r_mirrors)) return false;
	// [Doruk-Aksoy] Nor has a wall copying a sector portal, which HWWall::Process hands to SkyLine.
	if (renderType == RENDERWALL_M1S && zx::portaltable::ComputeWallShowsPortal(true, seg->linedef->rc.special, seg->linedef->rc.portaltransferred)) return false;
	// [Doruk-Aksoy] Nor has a line portal's window, which the portal pass draws.
	if (renderType == RENDERWALL_M1S && IsPortalWindow(seg)) return false;

	int texpos = side_t::mid;
	if (!PartOf(renderType, texpos)) { g_fbSpecial++; g_fellBack++; return false; }
	// [rc4l] A two-sided middle needs the sector behind it, since DoMidTexture hangs it by its own height and clips it against both sides (ComputeMiddleClip).
	const bool twoSidedMid = (renderType == RENDERWALL_M2S || renderType == RENDERWALL_M2SNF);
	if (twoSidedMid && seg->backsector == NULL) { g_fbMiddle++; g_fellBack++; return false; }

	const void *mat = zx::materials::MaterialForTextureId(seg->sidedef->rc.GetTexture((side_t::ETexpart)texpos));
	// [rc4l] The sector flat a gap is filled with, by its BASE id, so an animated floor keeps animating there.
	FTextureID gapTex;
	gapTex.SetInvalid();
	// [rc4l] A sloped step with NO texture on the sidedef is drawn with the SECTOR'S FLAT.
	//
	// GLWall::Process falls back to it when both sectors are sloped and neither plane is sky --
	// "render it anyway with the sector's floor texture. With a background sky there are ugly holes
	// otherwise and slopes are simply not precise enough to match in any case." Without this the map
	// does not account for 131 of dbab04's parts, 38 uppers and 93 lowers, all of them on the map
	// with 337 sloped pieces.
	// [rc4l] A flat one is FLOODED: GL paints the gap with the back plane seen through it (FloodLowerGap, FloodUpperGap), where the bake left a hole.
	if (mat == NULL && seg->backsector != NULL &&
	    (renderType == RENDERWALL_TOP || renderType == RENDERWALL_BOTTOM))
	{
		sector_t *fs = seg->frontsector, *bs = seg->backsector;
		const bool ceilingPart = (renderType == RENDERWALL_TOP);
		const secplane_core_t &fp = ceilingPart ? fs->rc.ceilingplane : fs->rc.floorplane;
		const secplane_core_t &bp = ceilingPart ? bs->rc.ceilingplane : bs->rc.floorplane;
		const int which = ceilingPart ? sector_t::ceiling : sector_t::floor;
		const subsector_t *sub = seg->Subsector;
		zx::surfaces::GapInputs g = {};
		g.top = ceilingPart;
		g.sloped = (fp.a | fp.b | bp.a | bp.b) != 0;
		g.frontSky = fs->rc.GetTexture(which) == skyflatnum;
		g.backSky = bs->rc.GetTexture(which) == skyflatnum;
		g.backPortal = bs->StackOf(which) != NULL;
		g.transdoor = bs->transdoor;
		g.polyobj = (seg->sidedef->rc.Flags & WALLF_POLYOBJ) != 0;
		g.fixAbuse = bs->e != NULL && bs->e->rcXFloor.ffloors.Size() != 0 &&
			(bs->e->rcXFloor.ffloors[0]->flags & (FF_FIX | FF_SEETHROUGH)) == FF_FIX;
		g.fakeFlat = sub == NULL || sub->render_sector != sub->sector || fs != sub->sector;
		g.hasPartner = seg->PartnerSeg != NULL && seg->PartnerSeg->Subsector != NULL &&
			!(seg->PartnerSeg->Subsector->hacked & 4);
		const int fill = zx::surfaces::ComputeGapFill(g);
		if (fill == zx::surfaces::kGapFrontFlat)
		{
			gapTex = fs->rc.GetTexture(which);
			mat = zx::materials::MaterialForTextureId(gapTex);
		}
		else if (fill == zx::surfaces::kGapFlood)
		{
			gapTex = bs->rc.GetTexture(which);
			mat = zx::materials::MaterialForTextureId(gapTex);
			if (mat != NULL)
			{
				GLSectorPlane sp;
				sp.GetFromSector(bs, which);
				zx::levelmesh::PlaneUVTransform uvt;
				zx::surfaces::PlaneUVFor(sp, mat, uvt);
				const zx::levelmesh::PlaneUVAffine a = zx::levelmesh::ComputePlaneUVAffine(uvt);
				out.flood = true;
				out.floodCeiling = ceilingPart;
				// [rc4l] GL floods at the back plane's height at the seg's first vertex, sloped or not.
				out.floodZ = FIXED2FLOAT(bp.ZatPoint(seg->v1));
				out.floodUV[0] = a.ux; out.floodUV[1] = a.uy; out.floodUV[2] = a.u0;
				out.floodUV[3] = a.vx; out.floodUV[4] = a.vy; out.floodUV[5] = a.v0;
				out.floodSector = bs;
			}
		}
	}
	if (mat == NULL) { g_fbNoTexture++; g_fellBack++; return false; }

	FTexCoordInfo tci;
	zx::materials::MaterialTexCoordInfo(mat, &tci, seg->sidedef->rc.GetTextureXScale((side_t::ETexpart)texpos),
		seg->sidedef->rc.GetTextureYScale((side_t::ETexpart)texpos));
	const float th = (float)tci.mRenderHeight;
	if (th == 0.f) { g_fbNoTexture++; g_fellBack++; return false; }

	const float rowOfs = FIXED2FLOAT(tci.RowOffset(
		seg->sidedef->rc.GetTextureYOffset((side_t::ETexpart)texpos)));
	float texTop = 0.f;
	if (!WallTextureTopNow(seg, renderType, th, rowOfs, texTop)) { g_fbNoSpan++; g_fellBack++; return false; }
	const sector_t *rf = AlignSector(seg, false), *rb = AlignSector(seg, true);
	const int lineFlags = seg->linedef->rc.flags;
	// Both ends, so a slope stays a slope. Evaluated at the LINE's vertices rather than the seg's,
	// because that is the span GL draws -- see the fracleft note below.
	const vertex_t *lv1 = seg->linedef->v1, *lv2 = seg->linedef->v2;
	if (seg->sidedef != seg->linedef->sidedef[0]) { lv1 = seg->linedef->v2; lv2 = seg->linedef->v1; }
	const fixed_t px[2] = { lv1->rc.x, lv2->rc.x };   // [rc4l] the copy's, which a polyobject's blend moves
	const fixed_t py[2] = { lv1->rc.y, lv2->rc.y };
	// Both ends' heights first: the upper's and the lower's clamps are decided by the pair, not by
	// each end on its own -- see SpanBothEnds.
	WallHeights hEnd[2];
	HeightsAt(seg, px[0], py[0], hEnd[0]);
	HeightsAt(seg, px[1], py[1], hEnd[1]);
	float spanTop[2] = { 0.f, 0.f }, spanBottom[2] = { 0.f, 0.f };
	if (twoSidedMid)
	{
		// [rc4l] The hanging texture, and then GL's own clip -- which is not the opening.
		//
		// texTop already carries the pegging and the row offset; the texture hangs its own height
		// below it. What survives is decided by ComputeMiddleClip, which asks the four planes the
		// questions DoMidTexture asks rather than assuming the gap between the two nearest ones.
		MidTextureClip c;
		c.texTop = texTop;
		c.texBottom = texTop - th;
		const side_t *sd = seg->sidedef;
		c.hasUpper = NonNullTexture(sd->rc.GetTexture(side_t::top));
		c.hasLower = NonNullTexture(sd->rc.GetTexture(side_t::bottom));
		c.frontCeilingSky = WallFront(seg)->rc.GetTexture(sector_t::ceiling) == skyflatnum;
		c.backCeilingSky = WallBack(seg)->rc.GetTexture(sector_t::ceiling) == skyflatnum;
		c.wrap = (lineFlags & ML_WRAP_MIDTEX) != 0 || (sd->rc.Flags & WALLF_WRAP_MIDTEX) != 0;
		// GL clips to planes unless both sides really are the same sector with nothing forcing it.
		c.clipToPlanes = (rf != rb) || c.wrap || rf->GetHeightSec() != NULL;
		WallPart p0, p1;
		ComputeMiddleClip(hEnd[0], hEnd[1], c, p0, p1);
		spanTop[0] = p0.top; spanBottom[0] = p0.bottom;
		spanTop[1] = p1.top; spanBottom[1] = p1.bottom;
	}
	else if (!SpanBothEnds(renderType, hEnd[0], hEnd[1], spanTop, spanBottom))
		{ g_fbNoSpan++; g_fellBack++; return false; }

	// GL's own test: nothing to draw only when BOTH ends are empty.
	if (!(spanTop[0] > spanBottom[0] || spanTop[1] > spanBottom[1]))
		{ g_fbNoSpan++; g_fellBack++; return false; }

	// [rc4l] And a wall that pinches out is CUT SHORT, not turned into a triangle -- see
	// ComputeWallPinch. The fractions come back with it, and both the ends and the horizontal
	// texture coordinate move to where the wall actually stops.
	WallPinch pinch;
	ComputeWallPinch(spanTop, spanBottom, pinch);
	for (int e = 0; e < 2; e++)
	{
		out.ztop[e] = pinch.ztop[e];
		out.zbottom[e] = pinch.zbottom[e];
		out.vTop[e] = ComputeWallV(pinch.ztop[e], texTop, th);
		out.vBottom[e] = ComputeWallV(pinch.zbottom[e], texTop, th);
	}

	// [rc4l] CheckTexturePosition, which is where a wall's v coordinates actually END UP.
	//
	// GL runs this on every wall DoTexture makes, immediately before putting it in the render list:
	// subtract floor(min(uplft.v, uprgt.v)) from all four, so the quad starts inside its first copy
	// of the texture. On a wall that REPEATS this is invisible -- a whole copy up or down looks the
	// same -- which is why the derivation could go without it and still read 100% on geometry.
	//
	// On a wall that CLAMPS it is the whole picture: outside [0,1] the clamp holds the edge texel and
	// the wall comes out as a smear of one row of pixels. 159 pieces on dbab04 sat a whole texture
	// away from the capture, 75 of them on clamping walls, and that is the half-percent the map-bake
	// A/B would not give up.
	//
	// Not for a two-sided middle: DoMidTexture writes its coordinates directly and never calls this.
	// Not for a canvas texture, which GL also skips.
	const bool canvas = zx::materials::MaterialIsCanvas(mat);
	if (fua_surface_vshift && !twoSidedMid && !canvas)
	{
		const float lead = (out.vTop[0] < out.vTop[1]) ? out.vTop[0] : out.vTop[1];
		const float sub = floorf(lead);
		out.vTop[0] -= sub; out.vTop[1] -= sub;
		out.vBottom[0] -= sub; out.vBottom[1] -= sub;
	}
	// [rc4l] And SetWallCoordinates' own shift for a camera texture, without which its v sat in [-1, 0] and the clamp showed one row of the picture.
	for (int e = 0; e < 2; e++)
	{
		out.vTop[e] = ComputeCanvasWallV(out.vTop[e], canvas);
		out.vBottom[e] = ComputeCanvasWallV(out.vBottom[e], canvas);
	}
	// [Doruk-Aksoy] The horizontal and the ends as fractions of the whole linedef in side order with the pinch applied, a polyobject's too, since its one quad stands for every seg of the side.
	{
		const vertex_t *lv1 = seg->linedef->v1, *lv2 = seg->linedef->v2;
		if (seg->sidedef != seg->linedef->sidedef[0]) { lv1 = seg->linedef->v2; lv2 = seg->linedef->v1; }
		const float ax = FIXED2FLOAT(lv1->rc.x), ay = FIXED2FLOAT(lv1->rc.y);   // [rc4l] the copy's, which a polyobject's blend moves
		const float bx = FIXED2FLOAT(lv2->rc.x), by = FIXED2FLOAT(lv2->rc.y);
		const float fracLeft = pinch.fracLeft;
		const float fracRight = pinch.fracRight;
		const float ul = tci.FloatToTexU(FIXED2FLOAT(tci.TextureOffset(
			seg->sidedef->rc.GetTextureXOffset((side_t::ETexpart)texpos))));
		const float texLength = tci.FloatToTexU(seg->sidedef->TexelLength);
		out.uLeft = ul + texLength * fracLeft;
		out.uRight = ul + texLength * fracRight;
		out.fracLeft = fracLeft;
		out.fracRight = fracRight;
		out.x1 = ax + fracLeft * (bx - ax);
		out.y1 = ay + fracLeft * (by - ay);
		out.x2 = ax + fracRight * (bx - ax);
		out.y2 = ay + fracRight * (by - ay);
	}
	out.material = mat;
	// The BASE texture, so an animated one keeps animating -- see MeshPiece::baseTex. The sector's
	// flat when that is what is being drawn, so the fallback animates too.
	// [rc4l] The BASE texture, and TexMan[] is not it.
	//
	// operator[] applies the animation translation, so it hands back whichever frame is showing right
	// now -- which changes every few tics and makes "the base texture" a moving target. Everything
	// downstream keys a batch on this, so an animated wall then looked like it had moved to a
	// different batch several times a second: 311,437 rebatches on dbab04, each one a full scene
	// rebuild. ByIndex skips the translation, which is what MeshPiece::baseTex says it wants.
	out.baseTex = TexMan.ByIndex((gapTex.isValid() ? gapTex : seg->sidedef->rc.GetTexture((side_t::ETexpart)texpos)).GetIndex());
	if (out.baseTex == NULL || ((FTexture *)out.baseTex)->Name.Len() == 0)
		out.baseTex = (mat != NULL) ? (const void *)zx::materials::MaterialTexture(mat) : NULL;
	out.texTop = texTop;
	out.texHeight = th;
	out.rowOffset = rowOfs;
	out.vShifted = fua_surface_vshift && !twoSidedMid && !canvas;
	out.canvas = canvas;
	out.valid = true;
	g_derived++;
	return true;
}

}} // namespace zx::surfaces
