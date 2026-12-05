// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/sprites/pspritebuild.h"
#include "features/gamecopy/level.h"   // [rc4l] the level as the render copy holds it
#include "features/frame/computation/oracle_compute.h"   // [rc4l] OracleTally

#include "features/sprites/spritebuild.h"
#include "features/levelmesh/pointlight.h"   // [rc4l] ActorDynamicLight
#include "features/levelmesh/computation/modellight_compute.h"   // [Doruk-Aksoy] ComputeModelPerPixelLight
#include "features/sprites/computation/pspritequad_compute.h"
#include "features/sprites/computation/spritelight_compute.h"
#include "features/sprites/computation/spritestyle_compute.h"   // [rc4l] ComputeWeaponStyle
#include "features/sprites/computation/weaponease_compute.h"   // [rc4l] ComputeWeaponEase
#include "features/levelmesh/levelmesh.h"   // [rc4l] LightListBottom
#include "features/draw2d/computation/quad2d_compute.h"
#include "features/hwrender/computation/fuzz_compute.h"   // [rc4l] ComputeFuzzKind
#include "features/levelmesh/computation/shading_compute.h"
#include "features/draw2d/record.h"
#include "features/viewsetup/viewsetup.h"
#include "features/viewsetup/spriteview.h"
#include "features/materials/materials.h"
#include "computation/psprite_overlay_compute.h"
#include "features/sprites/modelbuild.h"                           // [rc4l] CaptureModelFrames, a HUD model's surfaces
#include "features/sprites/computation/modelpose_compute.h"        // [rc4l] ComputeHUDModelMatrix
#include "features/levelmesh/modelmesh.h"                          // [rc4l] the model capture
#include "features/models/models.h"   // [rc4l] gl_FindModelFrame and the models
#include "p_pspr.h"                                                // [rc4l] WEAPONTOP
#include <cstddef>

#include "sbar.h"
#include "r_state.h"
#include "r_utility.h"
#include "v_video.h"
#include "doomstat.h"
#include "d_player.h"
#include "g_level.h"
#include "p_3dfloors.h"
#include "c_dispatch.h"
#include "r_data/colormaps.h"
#include "r_data/renderstyle.h"
#include "textures/textures.h"
#include "g_shared/a_pickups.h"

// [rc4l] GL's view state and settings the derivation still reads, until the renderer interface supplies them (P5).
#include "features/fakeflat/fakeflat.h"   // [rc4l] gl_FakeFlat
#include "features/rendersettings/rendersettings.h"   // [rc4l] RenderShadingEnv, gl_ClampLight, getExtraLight
#include "features/rendersettings/colormap.h"   // [rc4l] FColormap
#include "features/materials/spriteframe.h"   // [rc4l] gl_GetSpriteFrame
#include "features/gamecopy/players.h"   // [rc4l] the player records the weapon is drawn from
#include "features/gamecopy/tintsubject.h"   // [rc4l] TintSubject
#include "features/damage-tint/damagetint.h"   // [rc4l] DamageTint_WeaponGradient
EXTERN_CVAR(Int, screenblocks)

#include <string.h>
#include <utility>   // [Doruk-Aksoy] std::pair
#include <vector>
#include "features/sector-glow/sectorglow.h"	// [Doruk-Aksoy] the floor's glow
#include "features/decorate-uzdoom/classprops.h"	// [Doruk-Aksoy] WeaponScaleX, WeaponScaleY

EXTERN_CVAR(Bool, r_drawplayersprites)
EXTERN_CVAR(Bool, r_deathcamera)
EXTERN_CVAR(Bool, st_scale)
EXTERN_CVAR(Float, transsouls)
EXTERN_CVAR(Int, r_fuzztype)
EXTERN_CVAR(Bool, r_lights)
EXTERN_CVAR(Bool, r_light_sprites)
EXTERN_CVAR(Bool, cl_interpolateweapons)

// [rc4l] Derive the weapon beside GL's and compare the two quad for quad, for fua_psprite_report.
CVAR(Bool, fua_psprite_check, false, CVAR_FUA_DEV_MODE)

namespace zx { namespace sprites {

using zx::gamecopy::ActorRecord;
using zx::gamecopy::PlayerRecord;

namespace {

std::vector<zx::draw2d::Quad2D> g_gl, g_ours;
zx::frame::OracleTally g_check;   // [rc4l] frames compared, and how many differed
int g_checkedQuads = 0;

// [rc4l] A derived quad, recorded for the backend or, with the check on, held for the comparison.
void Emit(const zx::draw2d::Quad2D &q)
{
	if (fua_psprite_check) g_ours.push_back(q);
	else zx::draw2d::Record2D(q);
}

// [Doruk-Aksoy] Each layer's last corners by layer id, which its interpolation eases from (UZDoom's Prev and Vert).
std::vector<std::pair<int, PSpriteCornerHistory> > g_cornerHistory;

PSpriteCornerHistory &CornerHistoryOf(int layer)
{
	for (size_t i = 0; i < g_cornerHistory.size(); i++)
		if (g_cornerHistory[i].first == layer) return g_cornerHistory[i].second;
	g_cornerHistory.push_back(std::make_pair(layer, PSpriteCornerHistory()));
	return g_cornerHistory.back().second;
}

// [rc4l] DrawPSprite for one layer at (sx, sy): its frame, its screen rectangle, and the colour the caller worked out, with the dynamic light folded in as GL's record folds it.
void LayerQuad(const PlayerRecord *player, const pspdef_t *psp, fixed_t sx, fixed_t sy, int translation, const float rgba[4], const float dyn[3],
	int blend, int texMode, int fuzz, bool weaponLayer)
{
	bool mirror;
	FTextureID lump = gl_GetSpriteFrame(psp->sprite, psp->frame, 0, 0, &mirror);
	if (!lump.isValid()) return;
	if (psp->Flags & PSPF_FLIP) mirror = !mirror;
	const void *material = zx::materials::MaterialForTexture(TexMan[lump], true);
	zx::materials::SpriteFrameInfo fi;
	if (!zx::materials::MaterialSpriteFrame(material, fi)) return;

	PSpriteQuadIn in;
	in.sx = FIXED2FLOAT(sx); in.sy = FIXED2FLOAT(sy);
	in.rectLeft = fi.left; in.rectTop = fi.top; in.rectWidth = fi.width; in.rectHeight = fi.height;
	in.scaleX = FIXED2FLOAT(psp->scalex); in.scaleY = FIXED2FLOAT(psp->scaley);
	in.viewWidth = (float)viewwidth; in.viewHeight = (float)viewheight;
	in.windowX = (float)viewwindowx; in.windowY = (float)viewwindowy;
	in.widescreenRatio = WidescreenRatio;
	in.tallerThanWide = AspectTallerThanWide(WidescreenRatio);
	in.yAdjust = 0.f;
	if (player->hasWeapon && player->weaponYAdjust)
	{
		const float fYAd = FIXED2FLOAT(player->weaponYAdjust);
		if (screenblocks >= 11) in.yAdjust = fYAd;
		else if (!st_scale) in.yAdjust = FIXED2FLOAT(StatusBar->GetDisplacement()) * fYAd;
	}
	in.screenWidth = (float)SCREENWIDTH; in.screenHeight = (float)SCREENHEIGHT;
	in.mirror = (psp->Flags & PSPF_MIRROR) != 0;
	// [Doruk-Aksoy] uzdoom@e9c86017e4: the weapon's layers take its WeaponScaleX and WeaponScaleY, which a powerup's targeter does not.
	if (weaponLayer && player->weaponType != NULL)
	{
		in.baseScaleX = zx::decorateuzdoom::WeaponScaleX(player->weaponType);
		in.baseScaleY = zx::decorateuzdoom::WeaponScaleY(player->weaponType);
	}
	PSpriteQuad r;
	if (!ComputePSpriteQuad(in, r)) return;
	// [Doruk-Aksoy] uzdoom@8f74cebd44: its corners shifted, scaled and turned about its pivot, eased from the last tic's when it interpolates.
	PSpriteTransform t;
	for (int i = 0; i < 4; i++) { t.coordX[i] = (float)psp->coordx[i]; t.coordY[i] = (float)psp->coordy[i]; }
	t.rotation = psp->rotation;
	t.pivotX = (float)psp->pivotx; t.pivotY = (float)psp->pivoty;
	t.hAlign = psp->HAlign; t.vAlign = psp->VAlign;
	t.pivotPercent = (psp->Flags & PSPF_PIVOTPERCENT) != 0;
	t.flip = (psp->Flags & PSPF_FLIP) != 0;
	PSpriteCorners now, c;
	const bool drawn = ComputePSpriteCorners(in, r, t, now);
	ComputePSpriteCornerStep(CornerHistoryOf(psp->layer), player->bobIn.levelTime, now, psp->bInterpolate, FIXED2FLOAT(r_TicFrac), c);
	if (!drawn) return;

	zx::draw2d::Quad2D q;
	memset(&q, 0, sizeof(q));
	q.material = material;
	if (ComputePSpriteCornersUpright(c))
	{
		q.x = c.x[0]; q.y = c.y[0]; q.w = c.x[2] - c.x[0]; q.h = c.y[1] - c.y[0];
	}
	else
	{
		q.kind = zx::draw2d::kQuadFree;
		q.x = c.x[0]; q.y = c.y[0]; q.lx2 = c.x[1]; q.ly2 = c.y[1]; q.x3 = c.x[2]; q.y3 = c.y[2]; q.x4 = c.x[3]; q.y4 = c.y[3];
	}
	// [rc4l] A mirrored frame swaps its sprite UVs, as DrawPSprite takes them.
	q.u1 = mirror ? fi.ur : fi.ul; q.u2 = mirror ? fi.ul : fi.ur;
	q.v1 = fi.vt; q.v2 = fi.vb;
	q.r = rgba[0] + dyn[0] > 1.f ? 1.f : rgba[0] + dyn[0];
	q.g = rgba[1] + dyn[1] > 1.f ? 1.f : rgba[1] + dyn[1];
	q.b = rgba[2] + dyn[2] > 1.f ? 1.f : rgba[2] + dyn[2];
	q.a = rgba[3];
	q.blend = blend;
	q.translation = translation;
	q.texMode = texMode;
	q.fixedColormap = (int)gl_fixedcolormap;
	q.fuzz = fuzz;
	// [rc4l] DrawPSprite's damage tint, by the player's own style over the frame's span.
	const ActorRecord *const mo = zx::gamecopy::Record(player->mo);
	if (mo != NULL)
	{
		const zx::gamecopy::TintSubject tint = { mo->id, mo->playerBody, mo->tintActive, mo->tintTexture };
		DamageTint_WeaponGradient(tint, mo->RenderStyle.BlendOp, mo->RenderStyle.Flags, fi.vt, fi.vb, q.tint);
	}
	Emit(q);
}

// [rc4l] Every field the backend draws from, bit for bit; the window a quad is for is stamped later and left out.
// [rc4l] gl_RenderHUDModel for one layer: the layer's model frame, when MODELDEF gives it one, captured over the world in the layer's colour and dynamic light and without fog, as GL draws it after clearing the depth buffer.
void HUDModelLayer(const PlayerRecord *player, const pspdef_t *psp, fixed_t sx, fixed_t sy, const float rgba[4], const float dyn[3], const FRenderStyle &style)
{
	const PClass *weapon = player->weaponType;
	const ActorRecord *const mo = zx::gamecopy::Record(player->mo);
	if (weapon == NULL || mo == NULL) return;
	FSpriteModelFrame *smf = gl_FindModelFrame(weapon, psp->state->sprite, psp->state->GetFrame(), false);
	if (smf == NULL) return;
	const HUDModelPose pose = { { smf->xscale, smf->zscale, smf->yscale },
		{ smf->xoffset / smf->xscale, smf->zoffset / smf->zscale, smf->yoffset / smf->yscale },
		FIXED2FLOAT(sx), FIXED2FLOAT(sy - WEAPONTOP), float(double(smf->angleoffset) * 180. / ANGLE_180), smf->pitchoffset, smf->rolloffset };
	float eye[16], toMesh[16];
	ComputeHUDModelMatrix(pose, eye);
	zx::hwrender::BackendCamera cam = {};
	zx::viewsetup::ViewCameraFromEngine(cam);
	if (!zx::hwrender::ComputeEyeToMesh(cam, eye, toMesh)) return;
	FColormap none;
	none.Clear();
	zx::levelmesh::MeshPiece look;
	const int blend = StyleBlendMode(style, rgba[3]);
	// [rc4l] Sorted at the eye, so a translucent one is drawn last.
	zx::levelmesh::ModelPieceLook(255, 255, 0, none, false, dyn, 0xffffff, ComputePlainDrawLook(rgba[3]), blend, cam.x, cam.y, cam.z, look);
	look.colorR = rgba[0];
	look.colorG = rgba[1];
	look.colorB = rgba[2];
	look.softLight = -1.f;
	look.fogDensity = 0.f;
	look.fogMode = 0;
	look.hud = true;
	// [Doruk-Aksoy] uzdoom@62afe5f0 hw_weapon.cpp: a weapon model lit per pixel by the lights at its player, as the world's models are.
	const FModel *const first = smf->models[0];
	zx::levelmesh::ModelPixelLight(*mo, zx::levelmesh::ComputeModelPerPixelLight(zx::levelmesh::ModelLightsPerPixel(), first != NULL && first->IsVoxel(),
		(smf->flags & MDL_NOPERPIXELLIGHTING) != 0, style.BlendOp == STYLEOP_Shadow, zx::viewsetup::SpritesTakeDynamicLight(), false,
		(mo->renderflags2 & RF2_NODYNAMICLIGHTING) != 0), look);
	look.cullFace = ActorModelCull(mo->RenderStyle, true, smf->flags);
	zx::levelmesh::ModelCaptureBegin(look, toMesh, mo->who, zx::levelmesh::kModelDraw);
	CaptureModelFrames(smf, psp->state, psp->tics, weapon, 0);
	zx::levelmesh::ModelCaptureEnd();
}

bool SameQuad(const zx::draw2d::Quad2D &a, const zx::draw2d::Quad2D &b)
{
	const float fa[] = { a.x, a.y, a.w, a.h, a.u1, a.v1, a.u2, a.v2, a.r, a.g, a.b, a.a, a.lx2, a.ly2, a.x3, a.y3, a.x4, a.y4 };
	const float fb[] = { b.x, b.y, b.w, b.h, b.u1, b.v1, b.u2, b.v2, b.r, b.g, b.b, b.a, b.lx2, b.ly2, b.x3, b.y3, b.x4, b.y4 };
	return a.material == b.material && memcmp(fa, fb, sizeof(fa)) == 0 && a.clipL == b.clipL && a.clipT == b.clipT && a.clipR == b.clipR &&
		a.clipB == b.clipB && a.blend == b.blend && a.translation == b.translation && a.texMode == b.texMode && a.kind == b.kind &&
		a.fixedColormap == b.fixedColormap && a.fuzz == b.fuzz && memcmp(&a.tint, &b.tint, sizeof(a.tint)) == 0;
}

// [rc4l] PSPF_PLAYERTRANSLATED takes the player's own colours.
// [Doruk-Aksoy] uzdoom@7bea14e6b2: otherwise the layer's own A_OverlayTranslation.
int LayerTranslation(const PlayerRecord *player, const pspdef_t *psp)
{
	const ActorRecord *const mo = zx::gamecopy::Record(player->mo);
	return ((psp->Flags & PSPF_PLAYERTRANSLATED) && mo != NULL) ? (int)mo->Translation : psp->Translation;
}

} // namespace

// [rc4l] The player whose weapon is drawn, or NULL: as the software renderer, none from a chase camera or a dead camera's eye.
static const PlayerRecord *WeaponPlayer()
{
	const ActorRecord *const cam = zx::gamecopy::CameraOf(consoleplayer);
	const PlayerRecord *const player = cam != NULL ? zx::gamecopy::Player(cam->playerIndex) : NULL;
	const ActorRecord *const viewCamera = zx::gamecopy::ViewCamera();
	const PlayerRecord *const me = zx::gamecopy::Player(consoleplayer);
	if (!player || !r_drawplayersprites || viewCamera == NULL || viewCamera->playerIndex < 0 || (me != NULL && (me->cheats & CF_CHASECAM)) ||
	    (r_deathcamera && viewCamera->health <= 0)) return NULL;
	return player;
}

// [rc4l] The layers at the bob given, which P_BobWeapon steps once a frame.
static void BuildLayers(sector_t *viewsector, int viewArea, fixed_t bobX, fixed_t bobY, bool hudModels)
{
	const ActorRecord *const playermo = zx::gamecopy::CameraOf(consoleplayer);
	const PlayerRecord *const player = WeaponPlayer();
	if (player == NULL || playermo == NULL) return;

	// [rc4l] [overlay] The layers below the targeter in draw order, each fullbright unless its frame's GLDEFS says otherwise.
	std::vector<const pspdef_t *> layers;
	std::vector<bool> stateBright;
	for (size_t i = 0; i < player->layers.size(); i++)
	{
		const pspdef_t &pl = player->layers[i];
		if (pl.layer >= ps_targetcenter || pl.state == NULL) continue;
		layers.push_back(&pl);
		bool bright = false;
		if (player->fixedcolormap == NOFIXEDCOLORMAP)
		{
			const FTextureID lump = gl_GetSpriteFrame(pl.sprite, pl.frame, 0, 0, NULL);
			zx::materials::SpriteFrameInfo fi;
			const bool disable = lump.isValid() && zx::materials::MaterialSpriteFrame(zx::materials::MaterialForTexture(TexMan[lump], false), fi) &&
				fi.disableFullbright;
			bright = !!pl.state->GetFullbright() && !disable;
		}
		stateBright.push_back(bright);
	}

	zx::levelmesh::ShadingEnv env = RenderShadingEnv(false);
	int lightlevel = 0;
	FColormap cm;
	sector_t fs;
	sector_t *fakesec = viewsector;
	bool allbright = false, nobright = false;
	if (gl_fixedcolormap)
	{
		lightlevel = 255;
		cm.Clear();
		allbright = true;
	}
	else
	{
		fakesec = zx::fakeflat::RcFakeFlat(viewsector, &fs, false);
		lightlevel = gl_ClampLight(fakesec->rc.lightlevel);
		if (glset.lightmode == 8) lightlevel = ComputeSoftWeaponLight(zx::levelmesh::ComputeLightLevel(lightlevel, getExtraLight(), true, env));
		// [Doruk-Aksoy] features/sector-glow: the floor's own glow over its flat's.
		const zx::sectorglow::Glow floorGlow = zx::sectorglow::PlaneGlowOf(viewsector->rc, sector_t::floor);
		if (floorGlow.on)
			lightlevel = ComputeSpriteGlow(lightlevel, (int)(playermo->z - viewsector->rc.floorplane.ZatPoint(playermo->x, playermo->y)).Raw(),
				(int)floorGlow.height);
		if (viewsector->e->rcXFloor.ffloors.Size() && !glset.nocoloredspritelighting)
		{
			// [rc4l] The 3D floor band the eye is in lights and colours the weapon.
			TArray<lightlist_t> &lightlist = viewsector->e->rcXFloor.lightlist;
			for (unsigned i = 0; i < lightlist.Size(); i++)
			{
				if (zx::levelmesh::LightListBottom(viewsector, i, viewx, viewy) < player->viewz)
				{
					cm = lightlist[i].extra_colormap;
					cm.fogDensity = viewsector->rc.FogDensity;   // [Doruk-Aksoy] a band keeps its sector's fog density, as UZDoom's
					lightlevel = *lightlist[i].p_lightlevel;
					break;
				}
			}
		}
		else
		{
			cm.FromSector(fakesec->rc);
			if (glset.nocoloredspritelighting) cm.ClearColor();
		}
	}
	// [rc4l] Korshun: bright fog draws the weapon fullbright, keeping its light colour.
	if (glset.brightfog && ((zx::gamecopy::Level().flags & LEVEL_HASFADETABLE) || cm.FadeColor != 0)) lightlevel = 255;

	visstyle_t vis;
	memset(&vis, 0, sizeof(vis));
	vis.RenderStyle = playermo->RenderStyle;
	vis.alpha = playermo->alpha;
	vis.colormap = NULL;
	// [rc4l] The inventory altered the style between tics.
	const zx::gamecopy::ViewSource *const source = zx::gamecopy::ViewSourceOf(zx::gamecopy::IndexOf(playermo));
	if (source != NULL && source->altersWeapon)
	{
		vis = source->weaponVis;
		// [rc4l] Strife's inverted weapon sprite.
		if (vis.colormap >= SpecialColormaps[0].Colormap && vis.colormap < SpecialColormaps[SpecialColormaps.Size()].Colormap &&
		    gl_fixedcolormap == CM_DEFAULT) vis.RenderStyle.Flags |= STYLEF_InvertSource;
	}
	// [rc4l] The sprites' fuzz, transsouls and alpha1 rules, without their solid-sprite normalisation.
	const bool fuzzStyle = vis.RenderStyle.BlendOp >= STYLEOP_Fuzz && vis.RenderStyle.BlendOp <= STYLEOP_FuzzOrRevSub;
	if (fuzzStyle) vis.RenderStyle.CheckFuzz();
	const WeaponStyleOut weaponStyle = ComputeWeaponStyle(StyleOf(vis.RenderStyle), fuzzStyle, FIXED2FLOAT(vis.alpha), transsouls, r_fuzztype,
		StyleOf(LegacyRenderStyles[STYLE_Translucent]));
	vis.RenderStyle = RenderStyleOf(weaponStyle.style);
	const float trans = weaponStyle.trans;
	nobright = nobright || weaponStyle.noBright;

	bool anybright = false;
	for (size_t i = 0; i < layers.size() && !anybright; i++) anybright = !nobright && (allbright || stateBright[i]);
	lightlevel = ComputeBrightenedWeaponLight(lightlevel, anybright, glset.lightmode);
	// [rc4l] GL draws the weapon under light mode 2 when the level is in software lighting's 8.
	if (env.lightMode == 8) env.lightMode = 2;

	// [rc4l] GL's dynamic light persists from layer to layer, set only by a lit one, and the world's draws leave it at zero.
	float dyn[3] = { 0.f, 0.f, 0.f };
	const pspdef_t *const weaponLayer = zx::gamecopy::Layer(*player, ps_weapon);
	const fixed_t weaponx = weaponLayer != NULL ? weaponLayer->sx : fixed_t(0), weapony = weaponLayer != NULL ? weaponLayer->sy : fixed_t(0);
	for (size_t i = 0; i < layers.size(); i++)
	{
		const pspdef_t *psp = layers[i];
		const bool bright = !nobright && (allbright || stateBright[i]);
		FColormap cmc = cm;
		if (bright)
		{
			// [rc4l] Under water a fullbright layer keeps most of the colour, as a fullbright sprite does.
			int r = cmc.LightColor.r, g = cmc.LightColor.g, b = cmc.LightColor.b;
			ComputeFullbrightColor(fakesec != viewsector && viewArea == area_below, r, g, b);
			cmc.LightColor.r = (BYTE)r; cmc.LightColor.g = (BYTE)g; cmc.LightColor.b = (BYTE)b;
		}
		FRenderStyle layerStyle = vis.RenderStyle;
		if ((psp->Flags & (PSPF_RENDERSTYLE | PSPF_FORCESTYLE)) && psp->RenderStyle.AsDWORD != 0) layerStyle = psp->RenderStyle;
		float layertrans = trans;
		if (psp->Flags & (PSPF_ALPHA | PSPF_FORCEALPHA)) layertrans = FIXED2FLOAT(psp->alpha);

		float rgba[4];
		if (layerStyle.BlendOp == STYLEOP_Shadow)
		{
			rgba[0] = rgba[1] = rgba[2] = 0.2f;
			rgba[3] = 0.33f;
		}
		else
		{
			if (zx::viewsetup::SpritesTakeDynamicLight()) { dyn[0] = dyn[1] = dyn[2] = 0.f; zx::levelmesh::ActorLight(*playermo, dyn); }
			// [rc4l] gl_SetColor for a weapon: white under a fixed colormap, else the light colour at the weapon's light level.
			if (gl_fixedcolormap != CM_DEFAULT) rgba[0] = rgba[1] = rgba[2] = 1.f;
			else
			{
				int r, g, b;
				const int hw = zx::levelmesh::ComputeLightLevel(bright ? 255 : lightlevel, 0, true, env);
				zx::levelmesh::ComputeLightColor(hw, cmc.LightColor.d, cmc.blendfactor, env.lightMode, r, g, b);
				rgba[0] = r / 255.f; rgba[1] = g / 255.f; rgba[2] = b / 255.f;
			}
			rgba[3] = layertrans;
		}

		// [rc4l] [overlay] The weapon and flash ride the bob; an overlay follows the weapon's offset and the bob as its flags say, interpolating when asked.
		const bool ridesBob = (psp->layer == ps_weapon || psp->layer == ps_flash);
		int64_t addxRaw, addyRaw;
		ComputeOverlayDrawOffset(ridesBob, (int)psp->Flags, weaponx.Raw(), weapony.Raw(), bobX.Raw(), bobY.Raw(), &addxRaw, &addyRaw);
		fixed_t drawsx = psp->sx, drawsy = psp->sy;
		if (psp->bInterpolate && !ridesBob)
		{
			drawsx = psp->oldx + FixedMul(psp->sx - psp->oldx, r_TicFrac);
			drawsy = psp->oldy + FixedMul(psp->sy - psp->oldy, r_TicFrac);
		}
		fixed_t layerx = drawsx + fixed_t::FromRaw(addxRaw), layery = drawsy + fixed_t::FromRaw(addyRaw);
		if (ridesBob)
		{
			// [rc4l] cl_interpolateweapons: the weapon and flash eased between tics, this renderer's own ease beside GL's.
			static WeaponEase eases[2];
			int64_t easedX, easedY;
			const ActorRecord *const body = zx::gamecopy::Record(player->mo);
			ComputeWeaponEase(eases[psp->layer == ps_flash], cl_interpolateweapons, player->bobIn.levelTime, body ? body->who : NULL, layerx.Raw(), layery.Raw(),
				r_TicFrac.Raw(), &easedX, &easedY);
			layerx = fixed_t::FromRaw(easedX);
			layery = fixed_t::FromRaw(easedY);
		}
		if (hudModels) HUDModelLayer(player, psp, layerx, layery, rgba, dyn, layerStyle);
		else LayerQuad(player, psp, layerx, layery, LayerTranslation(player, psp), rgba, dyn,
			zx::draw2d::ComputeQuadBlend(layerStyle.BlendOp, layerStyle.DestAlpha), zx::draw2d::ComputeTextureMode(layerStyle.Flags, false),
			zx::hwrender::ComputeFuzzKind(r_fuzztype, weaponStyle.fuzzShader), true);
	}
}

void BuildPlayerSprites(sector_t *viewsector, int viewArea, bool hudModels)
{
	const PlayerRecord *player = WeaponPlayer();
	if (player == NULL) return;
	fixed_t bobX, bobY;
	WeaponBobFrom(player->bobIn, &bobX, &bobY);
	BuildLayers(viewsector, viewArea, bobX, bobY, hudModels);
}

void BuildTargeterSprites(const void *viewActor)
{
	const ActorRecord *const playermo = zx::gamecopy::CameraOf(consoleplayer);
	const PlayerRecord *const player = playermo != NULL ? zx::gamecopy::Player(playermo->playerIndex) : NULL;
	if (!player || (playermo->renderflags & RF_INVISIBLE) || !r_drawplayersprites || viewActor != playermo->who) return;
	// [rc4l] The targeter is always drawn plain: white, unlit, alpha blended.
	static const float white[4] = { 1.f, 1.f, 1.f, 1.f };
	static const float none[3] = { 0.f, 0.f, 0.f };
	static const int targetLayers[3] = { ps_targetcenter, ps_targetleft, ps_targetright };
	for (int i = 0; i < 3; i++)
	{
		const pspdef_t *psp = zx::gamecopy::Layer(*player, targetLayers[i]);
		if (psp && psp->state)
			LayerQuad(player, psp, psp->sx, psp->sy, LayerTranslation(player, psp), white, none, zx::draw2d::kBlend2DAlpha, zx::draw2d::kTexModulate, zx::hwrender::kFuzzNone, false);
	}
}

void NoteGLPSprite(const zx::draw2d::Quad2D &q)
{
	if (fua_psprite_check) g_gl.push_back(q);
}

void CheckFramePSprites()
{
	if (!fua_psprite_check) { g_gl.clear(); g_ours.clear(); return; }
	g_check.checked++;
	g_checkedQuads += (int)g_gl.size();
	const char *why = g_gl.size() != g_ours.size() ? "quad count" : NULL;
	for (size_t i = 0; why == NULL && i < g_gl.size(); i++)
		if (!SameQuad(g_gl[i], g_ours[i])) why = "quad";
	if (why != NULL)
	{
		if (zx::frame::ComputeOracleDiffer(g_check, 8))
		{
			const zx::draw2d::Quad2D none = {};
			const zx::draw2d::Quad2D &a = g_gl.empty() ? none : g_gl[0], &b = g_ours.empty() ? none : g_ours[0];
			zx::frame::ComputeOracleNote(g_check, "  %s: GL %u quads at %.6g,%.6g %.6gx%.6g rgba %.6g %.6g %.6g %.6g blend %d tm %d tr %d; ours %u at %.6g,%.6g %.6gx%.6g rgba %.6g %.6g %.6g %.6g blend %d tm %d tr %d\n",
				why, (unsigned)g_gl.size(), a.x, a.y, a.w, a.h, a.r, a.g, a.b, a.a, a.blend, a.texMode, a.translation,
				(unsigned)g_ours.size(), b.x, b.y, b.w, b.h, b.r, b.g, b.b, b.a, b.blend, b.texMode, b.translation);
		}
	}
	// [rc4l] GL's quads were recorded and drawn; ours were only compared.
	g_gl.clear();
	g_ours.clear();
}

}} // namespace zx::sprites

DEV_MODE_CCMD( fua_psprite_report )
{
	const zx::frame::OracleTally &t = zx::sprites::g_check;
	Printf( "weapon: %d frames derived beside GL (%d quads), %d differed\n%s", t.checked, zx::sprites::g_checkedQuads, t.differed, t.firsts.c_str( ) );
	zx::frame::ComputeOracleReset( zx::sprites::g_check );
	zx::sprites::g_checkedQuads = 0;
}
