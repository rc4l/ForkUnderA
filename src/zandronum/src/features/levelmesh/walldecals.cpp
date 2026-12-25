// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/levelmesh/walldecals.h"
#include "features/levelmesh/computation/walldecal_compute.h"
#include "features/levelmesh/flatmesh.h"                       // [rc4l] RegisterDecal
#include "features/levelmesh/captureshading.h"   // [Doruk-Aksoy] StartShadingRun
#include "features/levelmesh/wallcache.h"                      // [rc4l] the bake's parts and bands
#include "features/materials/materials.h"
#include "features/levelmesh/pointlight.h"   // [rc4l] PointDynamicLight
#include "features/viewsetup/viewsetup.h"   // [rc4l] SpritesTakeDynamicLight
#include "features/sprites/computation/spritestyle_compute.h"   // [rc4l] ComputeSpriteBlendMode
#include "features/udmf-keys/udmfcolors.h"   // [Doruk-Aksoy] ComputeModulateColor and the sector colour table

#include "features/gamecopy/decals.h"   // [rc4l] the decals as the render copy holds them
#include "actor.h"            // [rc4l] RF_*
#include "doomdata.h"         // [rc4l] ML_*
#include "r_defs.h"
#include "r_state.h"
#include "r_data/renderstyle.h"
#include "p_3dfloors.h"   // [rc4l] F3DFloor's flags, for the faces a decal lands on
#include "textures/textures.h"
#include "c_cvars.h"
#include "features/rendersettings/rendersettings.h"   // [rc4l] the render settings it reads
#include "features/telemetry/telemetry.h"

EXTERN_CVAR(Bool, r_lights)
EXTERN_CVAR(Bool, r_light_sprites)

namespace zx { namespace levelmesh {

static_assert((RF_RELUPPER >> 8) == kDecalRelUpper && (RF_RELLOWER >> 8) == kDecalRelLower && (RF_RELMID >> 8) == kDecalRelMid,
              "RF_REL* must match walldecal_compute.h");

namespace {

// [rc4l] The planes' texture heights a decal on seg's part hangs from, the front plane a 3D floor's model sector for a mid-clipped one, as DrawDecal picks them.
DecalHeightIn HeightIn(const zx::gamecopy::DecalRecord *decal, const seg_t *seg, int part)
{
	const sector_t *front = (decal->RenderFlags & RF_CLIPMASK) == RF_CLIPMID ? decal->Sector : seg->frontsector;
	const sector_t *back = seg->backsector;
	DecalHeightIn in;
	in.rel = int((decal->RenderFlags & RF_RELMASK) >> 8);
	in.part = part;
	in.unpegTop = (seg->linedef->rc.flags & ML_DONTPEGTOP) != 0;
	in.unpegBottom = (seg->linedef->rc.flags & ML_DONTPEGBOTTOM) != 0;
	in.z = FIXED2DBL(decal->Z);
	in.frontCeiling = FIXED2DBL(front->rc.GetPlaneTexZ(sector_t::ceiling));
	in.frontFloor = FIXED2DBL(front->rc.GetPlaneTexZ(sector_t::floor));
	in.backCeiling = back != NULL ? FIXED2DBL(back->rc.GetPlaneTexZ(sector_t::ceiling)) : 0.0;
	in.backFloor = back != NULL ? FIXED2DBL(back->rc.GetPlaneTexZ(sector_t::floor)) : 0.0;
	return in;
}

// [rc4l] One decal on one band of one part, registered as DrawDecal would draw it there.
void BuildDecal(const zx::gamecopy::DecalRecord *decal, side_t *side, const seg_t *seg, int part, const zx::surfaces::DerivedWallSpan &d,
	const zx::surfaces::DerivedWallLight &dl, const FColormap &partColormap, const PartBand &band, int onMirror, bool lit)
{
	if (decal->RenderFlags & RF_INVISIBLE) return;
	// [Doruk-Aksoy] The part first, since a decal is on one of a side's three parts and its material is not needed to tell which.
	double zpos;
	if (!ComputeDecalHeight(HeightIn(decal, seg, part), zpos)) return;
	FTexture *texture = TexMan[decal->PicNum];
	if (texture == NULL) return;
	const zx::materials::MaterialRef mat = zx::materials::MaterialForTexture(texture, true);
	zx::materials::MaterialInfo info;
	if (!zx::materials::DescribeMaterial(mat, info)) return;

	const float scaleX = FIXED2FLOAT(decal->ScaleX), scaleY = FIXED2FLOAT(decal->ScaleY);
	DecalPicture pic;
	pic.width = info.renderWidth * scaleX;
	pic.height = info.renderHeight * scaleY;
	pic.leftOffset = info.leftOffset * scaleX;
	pic.topOffset = info.topOffset * scaleY;
	pic.scaleX = scaleX;
	pic.materialWidth = (float)info.materialWidth;
	pic.leftDistance = float(decal->LeftDistance);
	pic.zpos = zpos;
	pic.flipx = (decal->RenderFlags & RF_XFLIP) != 0;
	pic.flipy = (decal->RenderFlags & RF_YFLIP) != 0;
	DecalWall wall;
	wall.x1 = d.x1; wall.y1 = d.y1; wall.x2 = d.x2; wall.y2 = d.y2;
	wall.fracLeft = d.fracLeft;
	wall.fracRight = d.fracRight;
	wall.texelLength = (float)side->TexelLength;
	for (int e = 0; e < 2; e++) { wall.ztop[e] = band.band.ztop[e]; wall.zbottom[e] = band.band.zbottom[e]; }
	DecalCorner dv[4];
	double top;
	if (!ComputeWallDecalQuad(wall, pic, dv, top)) return;

	const bool fullbright = (decal->RenderFlags & RF_FULLBRIGHT) != 0;
	int light, rel;
	ComputeDecalLight(fullbright, band.lightLevel, dl.relLight + getExtraLight(), light, rel);
	FColormap cm = partColormap;
	if (band.lightEntry >= 0) cm.CopyLightColor(band.lightFrom);
	if (gl_fixedcolormap) cm.Clear();
	if (glset.nocoloredspritelighting) cm.Decolorize();

	float dyn[3];
	if (lit)
	{
		fixed_t x, y;
		zx::gamecopy::DecalXY(*decal, side, x, y);
		zx::levelmesh::PointDynamicLight(x, y, FLOAT2FIXED(top), seg->Subsector, dyn);
	}
	MeshVertex quad[4];
	for (int i = 0; i < 4; i++) quad[i].Set(dv[i].x, dv[i].z, dv[i].y, dv[i].u, dv[i].v);
	const FRenderStyle &style = decal->RenderStyle;
	const bool redAlpha = (style.Flags & STYLEF_RedIsAlpha) != 0;
	unsigned int color = redAlpha ? (unsigned int)decal->AlphaColor : 0xffffffu;
	// [Doruk-Aksoy] features/udmf-keys: uzdoom@a8e7a7c9c9f6cd372a32ff5cf45ca6b55b24a73d HWDecal::DrawDecal's colour modulated by its wall's color_sprites, unless the view is fullbright.
	const unsigned held = zx::udmfkeys::SectorSpecialColor(seg->frontsector, zx::udmfkeys::kColorSprites);
	if (held != 0 && !gl_fixedcolormap) color = zx::udmfkeys::ComputeModulateColor(color, zx::udmfkeys::ComputeSpecialColor(held));
	RegisterDecal(quad, mat, decal->Translation, zx::sprites::ComputeSpriteBlendMode(style.BlendOp, style.SrcAlpha, style.DestAlpha, FIXED2FLOAT(decal->Alpha)), FIXED2FLOAT(decal->Alpha),
		light, rel, cm, redAlpha, color,
		(quad[0].x + quad[3].x) * 0.5f, (quad[0].z + quad[3].z) * 0.5f, (quad[0].y + quad[3].y) * 0.5f, lit ? dyn : NULL, onMirror);
}

} // namespace

void BuildWallDecals(const int *sideList, int count)
{
	ZX_ZONE("scene/decals");   // [rc4l] the decals on the walls the walks saw
	// [Doruk-Aksoy] Asked once a walk, as neither the dynamic lights nor the shading settings change while one hands its decals over.
	const bool lit = zx::viewsetup::SpritesTakeDynamicLight();
	StartShadingRun();
	for (int i = 0; i < count; i++)
	{
		side_t *side = &sides[sideList[i]];
		int decals;
		const zx::gamecopy::DecalRecord *const decal0 = zx::gamecopy::SideDecals(sideList[i], decals);
		if (decal0 == NULL) continue;
		const int segIndex = SideOwnerSeg(sideList[i]);
		if (segIndex < 0) continue;
		const seg_t *seg = &segs[segIndex];
		if (seg->linedef == NULL || seg->frontsector == NULL) continue;
		// [rc4l] A line mirror draws no wall but keeps its decals, which go on its face over its surface as RenderMirrorSurface draws them; a horizon keeps neither.
		const bool mirror = LineIsMirror(seg);
		if (!mirror && LineDrawsNoWall(seg)) continue;
		const int onMirror = mirror ? int(seg->linedef - lines) : -1;
		// [rc4l] Lit as the bake lit the wall, which bakes none it cannot light.
		zx::surfaces::DerivedWallLight lights3[kSideParts];
		FColormap partColormap;
		if (!zx::surfaces::BuildDerivedWallLights(seg, lights3, partColormap)) continue;
		for (int part = 0; part < kWallParts; part++)
		{
			// [Doruk-Aksoy] Each part in its own UDMF light, as the bake lights it.
			const zx::surfaces::DerivedWallLight &dl = lights3[ComputeWallPartSide(part)];
			zx::surfaces::DerivedWallSpan d;
			bool twoSidedMiddle;
			if (!DerivedPart(seg, part, d, twoSidedMiddle, mirror) || d.flood) continue;
			if (twoSidedMiddle)
			{
				zx::materials::MaterialInfo info;
				const bool masked = zx::materials::DescribeMaterial(d.material, info) && info.masked;
				if (!ComputeDecalsOnPart(true, LineMidBlend(seg->linedef, d.material).translucent, masked)) continue;
			}
			PartBand bands[kBandsPerPart];
			const int n = DerivedPartBands(seg, d, dl, bands);
			// [rc4l] Each band is a wall piece of its own in GL, which draws every decal of the side on it in turn.
			for (int b = 0; b < n; b++)
				for (int k = 0; k < decals; k++)
					BuildDecal(&decal0[k], side, seg, part, d, dl, partColormap, bands[b], onMirror, lit);
		}
		// [rc4l] ...and on each face the back sector's 3D floors put on this side, which GL draws with the plain walls unless the slab is fog, blends, or its texture is masked.
		FFFace faces[kMaxFFFaces];
		const zx::surfaces::DerivedWallLight &dl = lights3[kSideTop];
		const int nf = DerivedFFFaces(seg, dl, faces, kMaxFFFaces);
		for (int fi = 0; fi < nf; fi++)
		{
			const FFFace &f = faces[fi];
			if (f.rover->flags & (FF_FOG | FF_TRANSLUCENT | FF_ADDITIVETRANS)) continue;
			FTextureID texid;
			int texpos;
			if (!FFFaceTexture(seg, f.rover, texid, texpos)) continue;
			zx::materials::MaterialInfo info;
			if (zx::materials::DescribeMaterial(zx::materials::MaterialForTextureId(texid), info) && info.masked) continue;
			zx::surfaces::DerivedWallSpan d;
			d.x1 = f.x1; d.y1 = f.y1; d.x2 = f.x2; d.y2 = f.y2;
			d.fracLeft = 0.f; d.fracRight = 1.f;
			PartBand band;
			for (int e = 0; e < 2; e++) { band.band.ztop[e] = f.top[e]; band.band.zbottom[e] = f.bottom[e]; }
			band.lightLevel = f.light;
			band.lightFrom = f.lightFrom;
			band.lightEntry = f.lightIndex;
			for (int k = 0; k < decals; k++)
				BuildDecal(&decal0[k], side, seg, kPartMiddle, d, dl, partColormap, band, onMirror, lit);
		}
	}
}

}} // namespace zx::levelmesh
