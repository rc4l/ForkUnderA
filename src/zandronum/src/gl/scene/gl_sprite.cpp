/*
** gl_sprite.cpp
** Sprite/Particle rendering
**
**---------------------------------------------------------------------------
** Copyright 2002-2005 Christoph Oelckers
** All rights reserved.
**
** Redistribution and use in source and binary forms, with or without
** modification, are permitted provided that the following conditions
** are met:
**
** 1. Redistributions of source code must retain the above copyright
**    notice, this list of conditions and the following disclaimer.
** 2. Redistributions in binary form must reproduce the above copyright
**    notice, this list of conditions and the following disclaimer in the
**    documentation and/or other materials provided with the distribution.
** 3. The name of the author may not be used to endorse or promote products
**    derived from this software without specific prior written permission.
** 4. When not used as part of GZDoom or a GZDoom derivative, this code will be
**    covered by the terms of the GNU Lesser General Public License as published
**    by the Free Software Foundation; either version 2.1 of the License, or (at
**    your option) any later version.
** 5. Full disclosure of the entire project's source code, except for third
**    party libraries is mandatory. (NOTE: This clause is non-negotiable!)
**
** THIS SOFTWARE IS PROVIDED BY THE AUTHOR ``AS IS'' AND ANY EXPRESS OR
** IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
** OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
** IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR ANY DIRECT, INDIRECT,
** INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT
** NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
** DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
** THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
** (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
** THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
**---------------------------------------------------------------------------
**
*/
#include "gl/system/gl_system.h"
#include "p_local.h"
#include "p_effect.h"
#include "g_level.h"
#include "doomstat.h"
#include "gl/gl_functions.h"
#include "r_defs.h"
#include "r_sky.h"
#include "r_utility.h"

#include "gl/system/gl_interface.h"
#include "gl/system/gl_framebuffer.h"
#include "gl/system/gl_cvars.h"
#include "gl/renderer/gl_lightdata.h"
#include "gl/renderer/gl_renderstate.h"
#include "gl/renderer/gl_renderer.h"
#include "gl/data/gl_data.h"
#include "features/gldefs/glow.h"
#include "gl/scene/gl_drawinfo.h"
#include "gl/scene/gl_portal.h"
#include "gl/models/gl_models.h"
#include "gl/shaders/gl_shader.h"
#include "gl/textures/gl_material.h"
#include "gl/scene/gl_observer.h"
#include "features/viewsetup/spriteview.h"   // [rc4l] SpriteViewProvider, which gl_spriteview.cpp answers
const zx::viewsetup::SpriteViewProvider &gl_SpriteView();   // [rc4l] gl/scene/gl_spriteview.cpp
#include "features/materials/materials.h"   // [rc4l] ParticleTexture
#include "gl/utility/gl_clock.h"
#include "gl/data/gl_vertexbuffer.h"
// [BB] New #includes.
#include "gamemode.h"
#include "c_console.h"
#include "features/sprite-roll/computation/spriteroll_compute.h"	// [rc4l]
#include "features/sprites/computation/spriteframe_compute.h"	// [Doruk-Aksoy] ComputeSpriteVFlip, ComputeMirrorHidesSprite
#include "features/sprites/computation/spritestyle_compute.h"	// [rc4l] kHw*, which hw_styleflags must match
#include "features/sprites/computation/spritequad_compute.h"	// [Doruk-Aksoy] ComputeSpriteSquarePixels
#include "features/damage-tint/damagetint.h"	// [rc4l] damaging-floor sprite glow
#include "features/gamecopy/tintsubject.h"	// [rc4l] TintSubjectOf
#include "features/decorate-uzdoom/vanillatrans.h"	// [Doruk-Aksoy] r_vanillatrans

CVAR(Bool, gl_spritebrightfog, false, CVAR_ARCHIVE|CVAR_GLOBALCONFIG);
EXTERN_CVAR(Bool, r_usecolorblending)
EXTERN_CVAR(Bool, r_sprite_blend)
EXTERN_CVAR(Int, r_spriteclip)
EXTERN_CVAR(Float, r_sclipthreshold)
EXTERN_CVAR(Float, r_sclipfactor)
EXTERN_CVAR(Int, r_particles_style)
EXTERN_CVAR(Int, r_billboard_mode)
EXTERN_CVAR(Bool, r_billboard_particles)
EXTERN_CVAR(Bool, r_billboard_faces_camera)
EXTERN_CVAR(Bool, r_force_cambbpref)
EXTERN_CVAR(Int, r_enhanced_nv_stealth)
EXTERN_CVAR(Int, r_fuzztype)

extern bool r_showviewer;
EXTERN_CVAR (Float, transsouls)

extern TArray<spritedef_t> sprites;
extern TArray<spriteframe_t> SpriteFrames;
extern TArray<PalEntry> BloodTranslationColors;

enum HWRenderStyle
{
	STYLEHW_Normal,			// default
	STYLEHW_Solid,			// drawn solid (needs special treatment for sprites)
	STYLEHW_NoAlphaTest,	// disable alpha test
};
static_assert(STYLEHW_Normal == zx::sprites::kHwNormal && STYLEHW_Solid == zx::sprites::kHwSolid && STYLEHW_NoAlphaTest == zx::sprites::kHwNoAlphaTest,
	"HWRenderStyle must match spritestyle_compute.h");


void gl_SetRenderStyle(FRenderStyle style, bool drawopaque, bool allowcolorblending)
{
	int tm, sb, db, be;

	gl_GetRenderStyle(style, drawopaque, allowcolorblending, &tm, &sb, &db, &be);
	gl_RenderState.BlendEquation(be);
	gl_RenderState.BlendFunc(sb, db);
	gl_RenderState.SetTextureMode(tm);
}

CVAR(Bool, gl_nolayer, false, 0)

//==========================================================================
//
// 
//
//==========================================================================
// [Doruk-Aksoy] uzdoom@2b56800d, the choice the backend's sprites make too.
bool GLSprite_FacesCamera(const AActor *actor)
{
	return zx::sprites::ComputeSpriteFacesCamera(r_billboard_faces_camera, r_force_cambbpref, (actor->renderflags2 & RF2_BILLBOARDFACECAMERA) != 0,
		(actor->renderflags2 & RF2_BILLBOARDNOFACECAMERA) != 0);
}

void GLSprite::Draw(int pass)
{
	if (pass == GLPASS_DECALS || pass == GLPASS_LIGHTSONLY) return;



	bool additivefog = false;
	bool foglayer = false;
	int rel = fullbright? 0 : getExtraLight();

	if (pass==GLPASS_TRANSLUCENT)
	{
		// The translucent pass requires special setup for the various modes.

		// for special render styles brightmaps would not look good - especially for subtractive.
		if (RenderStyle.BlendOp != STYLEOP_Add)
		{
			gl_RenderState.EnableBrightmap(false);
		}

		gl_SetRenderStyle(RenderStyle, false, 
			// The rest of the needed checks are done inside gl_SetRenderStyle
			trans > 1.f - FLT_EPSILON && r_usecolorblending && gl_fixedcolormap == CM_DEFAULT && actor && 
			fullbright && gltexture && !gltexture->GetTransparent());

		if (hw_styleflags == STYLEHW_NoAlphaTest)
		{
			gl_RenderState.AlphaFunc(GL_GEQUAL, 0.f);
		}
		else
		{
			gl_RenderState.AlphaFunc(GL_GEQUAL, r_mask_sprite_threshold);
		}

		if (RenderStyle.BlendOp == STYLEOP_Shadow)
		{
			float fuzzalpha=0.44f;
			float minalpha=0.1f;

			// fog + fuzz don't work well without some fiddling with the alpha value!
			if (!gl_isBlack(Colormap.FadeColor))
			{
				float xcamera=FIXED2FLOAT(viewx);
				float ycamera=FIXED2FLOAT(viewy);

				float dist=Dist2(xcamera,ycamera, x,y);

				if (!Colormap.FadeColor.a) Colormap.FadeColor.a=clamp<int>(255-lightlevel,60,255);

				// this value was determined by trial and error and is scale dependent!
				float factor=0.05f+exp(-Colormap.FadeColor.a*dist/62500.f);
				fuzzalpha*=factor;
				minalpha*=factor;
			}

			gl_RenderState.AlphaFunc(GL_GEQUAL, r_mask_sprite_threshold);
			gl_RenderState.SetColor(0.2f,0.2f,0.2f,fuzzalpha, Colormap.desaturation);
			additivefog = true;
		}
		else if (RenderStyle.BlendOp == STYLEOP_Add && RenderStyle.DestAlpha == STYLEALPHA_One)
		{
			additivefog = true;
		}
	}
	if (RenderStyle.BlendOp!=STYLEOP_Shadow)
	{
		if (r_lights && gl_SpriteView().DynamicLightCount() && !gl_fixedcolormap && !fullbright)
		{
			gl_SetDynSpriteLight(r_light_sprites ? actor : NULL, r_light_particles ? particle : NULL);
		}
		gl_SetColor(lightlevel, rel, Colormap, trans);
	}
	gl_RenderState.SetObjectColor(ThingColor);

	// [rc4l] features/damage-tint: players on damaging floors glow with the floor's color from the
	// feet up; no-op unless the actor qualifies. Must be unwound after the draw (end of Draw).
	bool damagetintglow = DamageTint_BeginSpriteGlow(zx::gamecopy::TintSubjectOf(actor), RenderStyle.BlendOp, RenderStyle.Flags, vt, vb);

	if (gl_isBlack(Colormap.FadeColor)) foglevel=lightlevel;

	if (RenderStyle.Flags & STYLEF_FadeToBlack) 
	{
		Colormap.FadeColor=0;
		additivefog = true;
	}

	if (RenderStyle.BlendOp == STYLEOP_RevSub || RenderStyle.BlendOp == STYLEOP_Sub)
	{
		if (!modelframe)
		{
			// non-black fog with subtractive style needs special treatment
			if (!gl_isBlack(Colormap.FadeColor))
			{
				foglayer = true;
				// Due to the two-layer approach we need to force an alpha test that lets everything pass
				gl_RenderState.AlphaFunc(GL_GREATER, 0);
			}
		}
		else RenderStyle.BlendOp = STYLEOP_Fuzz;	// subtractive with models is not going to work.
	}

	if (!foglayer) gl_SetFog(foglevel, rel, &Colormap, additivefog);
	else
	{
		gl_RenderState.EnableFog(false);
		gl_RenderState.SetFog(0, 0);
	}

	if (gltexture) gl_RenderState.SetMaterial(gltexture, CLAMP_XY, translation, OverrideShader, !!(RenderStyle.Flags & STYLEF_RedIsAlpha));
	else if (!modelframe) gl_RenderState.EnableTexture(false);

	if (!modelframe)
	{
		// [BB] Billboard stuff
		const bool drawWithXYBillboard = ( (particle && r_billboard_particles) || (!(actor && actor->renderflags & RF_FORCEYBILLBOARD)
		                                   //&& GLRenderer->mViewActor != NULL
		                                   && (r_billboard_mode == 1 || (actor && actor->renderflags & RF_FORCEXYBILLBOARD ))) );

		// [rc4l] uzdoom: [Nash]/[fgsfds] +ROLLSPRITE rotates the billboard about the sight vector.
		// Upstream's copy of this is float-sim (actor->Angles.Roll.Degrees); ours converts from the
		// fixed-point angle_t instead. Interpolated against PrevRoll so the sprite turns smoothly
		// between tics rather than stepping.
		const bool drawRollSpriteActor = ( actor != NULL && ( actor->renderflags & RF_ROLLSPRITE ) );
		// [Doruk-Aksoy] uzdoom@b3207871: a face sprite turned to the camera's bearing, an untextured particle by the setting alone.
		const bool drawBillboardFacingCamera = particle != NULL ? (bool)r_billboard_faces_camera :
			actor != NULL && (actor->renderflags & RF_SPRITETYPEMASK) == RF_FACESPRITE && GLSprite_FacesCamera(actor);

		gl_RenderState.Apply();

		Vector v1;
		Vector v2;
		Vector v3;
		Vector v4;

		if (drawWithXYBillboard || drawRollSpriteActor || drawBillboardFacingCamera)
		{
			// Rotate the sprite about the vector starting at the center of the sprite
			// triangle strip and with direction orthogonal to where the player is looking
			// in the x/y plane.
			float xcenter = (x1 + x2)*0.5;
			float ycenter = (y1 + y2)*0.5;
			float zcenter = (z1 + z2)*0.5;
			float viewYaw, viewPitch;
			gl_SpriteView().ViewAngles(viewYaw, viewPitch);
			float angleRad = DEG2RAD(270. - viewYaw);

			Matrix3x4 mat;
			mat.MakeIdentity();
			mat.Translate(xcenter, zcenter, ycenter);
			// [Doruk-Aksoy] uzdoom@cc8d84cd: a roll turns about the actor's origin, the XY tilt with it, unless +ROLLCENTER keeps it about the middle.
			const bool useOffsets = drawRollSpriteActor && !(actor->renderflags & RF_ROLLCENTER);
			const float xx = -xcenter + x, yy = -zcenter + z, zz = -ycenter + y;
			// [Doruk-Aksoy] uzdoom@111fd483, 586e8995: the turns with the map's pixel stretch undone, an XY billboard's outside the origin's offset and a roll's alone inside it.
			const float unstretch = (float)(1.0 / glset.pixelstretch);
			// [Doruk-Aksoy] Facing the camera takes the XY billboard's order, the turn to the camera's bearing first.
			const bool xyOrder = drawWithXYBillboard || drawBillboardFacingCamera;
			if (xyOrder) mat.Scale(1.f, unstretch, 1.f);
			if (drawBillboardFacingCamera)
			{
				const float xrel = xcenter - FIXED2FLOAT(viewx), yrel = ycenter - FIXED2FLOAT(viewy);
				const float absAngleDeg = (float)(atan2f(-yrel, xrel) * (180 / 3.14159265358979323846));
				mat.Rotate(0, 1, 0, (float)(270. - viewYaw) + absAngleDeg);
			}
			if (useOffsets) mat.Translate(xx, yy, zz);
			if (!xyOrder) mat.Scale(1.f, unstretch, 1.f);
			if (drawWithXYBillboard)
			{
				mat.Rotate(-sin(angleRad), 0, cos(angleRad), -viewPitch);
			}
			if (drawRollSpriteActor)
			{
				mat.Rotate(cos(angleRad), 0, sin(angleRad),
					zx::ComputeSpriteRollDegrees( actor->PrevRoll, actor->roll,
						// [rc4l] strong fixed_t -> the unit takes the raw 16.16 bits.
						( C_ShouldForceInterpolation() ? FRACUNIT : r_TicFrac ).Raw() ));
			}
			if (!xyOrder) mat.Scale(1.f, glset.pixelstretch, 1.f);
			if (useOffsets) mat.Translate(-xx, -yy, -zz);
			if (xyOrder) mat.Scale(1.f, glset.pixelstretch, 1.f);
			mat.Translate(-xcenter, -zcenter, -ycenter);
			v1 = mat * Vector(x1, z1, y1);
			v2 = mat * Vector(x2, z1, y2);
			v3 = mat * Vector(x1, z2, y1);
			v4 = mat * Vector(x2, z2, y2);
		}
		else
		{
			v1 = Vector(x1, z1, y1);
			v2 = Vector(x2, z1, y2);
			v3 = Vector(x1, z2, y1);
			v4 = Vector(x2, z2, y2);
		}

		// [rc4l] The sprite's corners, for a check against GL's sprites.
		if (gl_observer)
		{
			const float c1[3] = { v1[0], v1[1], v1[2] }, c2[3] = { v2[0], v2[1], v2[2] };
			const float c3[3] = { v3[0], v3[1], v3[2] }, c4[3] = { v4[0], v4[1], v4[2] };
			gl_observer->Sprite(*this, c1, c2, c3, c4);
		}


		FFlatVertex *ptr;
		unsigned int offset, count;
		ptr = GLRenderer->mVBO->GetBuffer();
		ptr->Set(v1[0], v1[1], v1[2], ul, vt);
		ptr++;
		ptr->Set(v2[0], v2[1], v2[2], ur, vt);
		ptr++;
		ptr->Set(v3[0], v3[1], v3[2], ul, vb);
		ptr++;
		ptr->Set(v4[0], v4[1], v4[2], ur, vb);
		ptr++;
		GLRenderer->mVBO->RenderCurrent(ptr, GL_TRIANGLE_STRIP, &offset, &count);

		if (foglayer)
		{
			// If we get here we know that we have colored fog and no fixed colormap.
			gl_SetFog(foglevel, rel, &Colormap, additivefog);
			gl_RenderState.SetFixedColormap(CM_FOGLAYER);
			gl_RenderState.BlendEquation(GL_FUNC_ADD);
			gl_RenderState.BlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
			gl_RenderState.Apply();
			GLRenderer->mVBO->RenderArray(GL_TRIANGLE_STRIP, offset, count);
			gl_RenderState.SetFixedColormap(CM_DEFAULT);
		}
	}
	else
	{
		// [rc4l] The model as GL draws it, its surfaces also reported to a check against GL (gl_observer).
		gl_RenderModel(this);
	}

	if (pass==GLPASS_TRANSLUCENT)
	{
		gl_RenderState.EnableBrightmap(true);
		gl_RenderState.BlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		gl_RenderState.BlendEquation(GL_FUNC_ADD);
		gl_RenderState.SetTextureMode(TM_MODULATE);
	}

	if (damagetintglow) DamageTint_EndSpriteGlow(); // [rc4l] features/damage-tint

	gl_RenderState.SetObjectColor(0xffffffff);
	gl_RenderState.EnableTexture(true);
	gl_RenderState.SetDynLight(0,0,0);
}


//==========================================================================
//
// 
//
//==========================================================================
inline void GLSprite::PutSprite(bool translucent)
{
	int list;
	// [BB] Allow models to be drawn in the GLDL_TRANSLUCENT pass.
	if (translucent || !modelframe)
	{
		list = GLDL_TRANSLUCENT;
	}
	else
	{
		list = GLDL_MODELS;
	}

	// [TP/BB] This makes sure that actors, which have FixedColormap set, are rendered accordingly.
	// For example a player using a doom sphere is rendered red for the other players.
	// [rc4l] ZX_TODO_FIXEDCOLORMAP: FColormap lost its per-sprite colormap index upstream
	// (c47c7421a); restore via per-object SetFixedColormap once the render state grows it
	// at the shader-consolidation flights. Tracked in docs/renderer-staircase.md.
	//if ( this->actor && this->actor->FixedColormap != NOFIXEDCOLORMAP )
	//	this->Colormap.colormap = CM_FIRSTSPECIALCOLORMAP + this->actor->FixedColormap;

	gl_drawinfo->drawlists[list].AddSprite(this);
}

//==========================================================================
//
// 
//
//==========================================================================
void GLSprite::SplitSprite(sector_t * frontsector, bool translucent)
{
	GLSprite copySprite;
	fixed_t lightbottom;
	float maplightbottom;
	unsigned int i;
	bool put=false;
	TArray<lightlist_t> & lightlist=frontsector->e->XFloor.lightlist;

	for(i=0;i<lightlist.Size();i++)
	{
		// Particles don't go through here so we can safely assume that actor is not NULL
		if (i<lightlist.Size()-1) lightbottom=lightlist[i+1].plane.ZatPoint(actor->x,actor->y);
		else lightbottom=frontsector->floorplane.ZatPoint(actor->x,actor->y);

		maplightbottom=FIXED2FLOAT(lightbottom);
		if (maplightbottom<z2) maplightbottom=z2;

		if (maplightbottom<z1)
		{
			copySprite=*this;
			copySprite.lightlevel = gl_ClampLight(*lightlist[i].p_lightlevel);
			copySprite.Colormap.CopyLightColor(lightlist[i].extra_colormap);

			if (glset.nocoloredspritelighting)
			{
				int v = (copySprite.Colormap.LightColor.r + copySprite.Colormap.LightColor.g + copySprite.Colormap.LightColor.b )/3;
				copySprite.Colormap.LightColor.r=
				copySprite.Colormap.LightColor.g=
				copySprite.Colormap.LightColor.b=(255+v+v)/3;
			}

			z1=copySprite.z2=maplightbottom;
			vt=copySprite.vb=copySprite.vt+ 
				(maplightbottom-copySprite.z1)*(copySprite.vb-copySprite.vt)/(z2-copySprite.z1);
			copySprite.PutSprite(translucent);
			put=true;
		}
	}
}


void GLSprite::SetSpriteColor(sector_t *sector, fixed_t center_y)
{
	fixed_t lightbottom;
	float maplightbottom;
	unsigned int i;
	TArray<lightlist_t> & lightlist=actor->Sector->e->XFloor.lightlist;

	for(i=0;i<lightlist.Size();i++)
	{
		// Particles don't go through here so we can safely assume that actor is not NULL
		if (i<lightlist.Size()-1) lightbottom=lightlist[i+1].plane.ZatPoint(actor->x,actor->y);
		else lightbottom=sector->floorplane.ZatPoint(actor->x,actor->y);

		//maplighttop=FIXED2FLOAT(lightlist[i].height);
		maplightbottom=FIXED2FLOAT(lightbottom);
		if (maplightbottom<z2) maplightbottom=z2;

		if (maplightbottom<float(center_y))
		{
			lightlevel=*lightlist[i].p_lightlevel;
			Colormap.CopyLightColor(lightlist[i].extra_colormap);

			if (glset.nocoloredspritelighting)
			{
				int v = (Colormap.LightColor.r + Colormap.LightColor.g + Colormap.LightColor.b )/3;
				Colormap.LightColor.r=
				Colormap.LightColor.g=
				Colormap.LightColor.b=(255+v+v)/3;
			}
			return;
		}
	}
}

//==========================================================================
//
// 
//
//==========================================================================

void GLSprite::PerformSpriteClipAdjustment(AActor *thing, fixed_t thingx, fixed_t thingy, float spriteheight)
{
	bool smarterclip = false; // Set to true if one condition triggers the test below
	// [Kaori-Chani] features/net-snapshot: `player` is per-actor and a mirror pawn has none, so a
	// remote player's mirror is clipped as a player by its class instead.
	if (((thing->player || thing->IsKindOf(RUNTIME_CLASS(APlayerPawn)) ||
		thing->flags3&MF3_ISMONSTER ||
		thing->IsKindOf(RUNTIME_CLASS(AInventory))) && (thing->flags&MF_ICECORPSE ||
		!(thing->flags&MF_CORPSE))) || (r_spriteclip == 3 && (smarterclip = true)) || r_spriteclip > 1)
	{
		float btm = 1000000.0f;
		float top = -1000000.0f;
		extsector_t::xfloor &x = thing->Sector->e->XFloor;

		if (x.ffloors.Size())
		{
			for (unsigned int i = 0; i < x.ffloors.Size(); i++)
			{
				F3DFloor * ff = x.ffloors[i];
				fixed_t floorh = ff->top.plane->ZatPoint(thingx, thingy);
				fixed_t ceilingh = ff->bottom.plane->ZatPoint(thingx, thingy);
				if (floorh == thing->floorz)
				{
					btm = FIXED2FLOAT(floorh);
				}
				if (ceilingh == thing->ceilingz)
				{
					top = FIXED2FLOAT(ceilingh);
				}
				if (btm != 1000000.0f && top != -1000000.0f)
				{
					break;
				}
			}
		}
		else if (thing->Sector->heightsec && !(thing->Sector->heightsec->MoreFlags & SECF_IGNOREHEIGHTSEC))
		{
			if (thing->flags2&MF2_ONMOBJ && thing->floorz ==
				thing->Sector->heightsec->floorplane.ZatPoint(thingx, thingy))
			{
				btm = FIXED2FLOAT(thing->floorz);
				top = FIXED2FLOAT(thing->ceilingz);
			}
		}
		if (btm == 1000000.0f)
			btm = FIXED2FLOAT(thing->Sector->floorplane.ZatPoint(thingx, thingy) - thing->floorclip);
		if (top == -1000000.0f)
			top = FIXED2FLOAT(thing->Sector->ceilingplane.ZatPoint(thingx, thingy));

		// +/-1 to account for the one pixel empty frame around the sprite.
		float diffb = (z2+1) - btm;
		float difft = (z1-1) - top;
		if (diffb >= 0 /*|| !gl_sprite_clip_to_floor*/) diffb = 0;
		// Adjust sprites clipping into ceiling and adjust clipping adjustment for tall graphics
		if (smarterclip)
		{
			// Reduce slightly clipping adjustment of corpses
			if (thing->flags & MF_CORPSE || spriteheight > fabs(diffb))
			{
				float ratio = clamp<float>((fabs(diffb) * (float)r_sclipfactor / (spriteheight + 1)), 0.5, 1.0);
				diffb *= ratio;
			}
			if (!diffb)
			{
				if (difft <= 0) difft = 0;
				if (difft >= (float)r_sclipthreshold)
				{
					// dumb copy of the above.
					if (!(thing->flags3&MF3_ISMONSTER) || (thing->flags&MF_NOGRAVITY) || (thing->flags&MF_CORPSE) || difft > (float)r_sclipthreshold)
					{
						difft = 0;
					}
				}
				if (spriteheight > fabs(difft))
				{
					float ratio = clamp<float>((fabs(difft) * (float)r_sclipfactor / (spriteheight + 1)), 0.5, 1.0);
					difft *= ratio;
				}
				z2 -= difft;
				z1 -= difft;
			}
		}
		if (diffb <= (0 - (float)r_sclipthreshold))	// such a large displacement can't be correct! 
		{
			// for living monsters standing on the floor allow a little more.
			if (!(thing->flags3&MF3_ISMONSTER) || (thing->flags&MF_NOGRAVITY) || (thing->flags&MF_CORPSE) || diffb < (-1.8*(float)r_sclipthreshold))
			{
				diffb = 0;
			}
		}
		z2 -= diffb;
		z1 -= diffb;
	}
}

//==========================================================================
//
// 
//
//==========================================================================

void GLSprite::Process(AActor* thing,sector_t * sector, bool footprint)
{
	sector_t rs;
	sector_t * rendersector;
	// don't draw the thing that's used as camera (for viewshifts during quakes!)
	if (thing == gl_SpriteView().ViewActor()) return;

	// Don't waste time projecting sprites that are definitely not visible.
	// [Doruk-Aksoy] A negative RenderRadius is never drawn, as in UZDoom.
	if (thing == NULL || thing->sprite == 0 || !thing->IsVisibleToPlayer() || thing->renderradius < 0)
	{
		return;
	}

	int spritenum = thing->sprite;
	fixed_t spritescaleX = thing->scaleX;
	fixed_t spritescaleY = thing->scaleY;
	if (thing->player != NULL)
	{
		P_CheckPlayerSprite(thing, spritenum, spritescaleX, spritescaleY);
	}

	// [Doruk-Aksoy] A client's legacy copy the snapshot draws a mirror for is hidden by this bit, not by RF_INVISIBLE, which stays the server's.
	if (thing->STFlags & STFL_SNAPGHOSTHIDDEN)
		return;

	if (thing->renderflags & RF_INVISIBLE || !thing->RenderStyle.IsVisible(thing->alpha))
	{
		if (!(thing->flags & MF_STEALTH) || !gl_fixedcolormap || !r_enhanced_nightvision)
			return; 
	}

	// If this thing is in a map section that's not in view it can't possibly be visible
	// [Doruk-Aksoy] unless it is a wide actor offered from a sector under it that the walk reached.
	if (!footprint && !(currentmapsection[thing->subsector->mapsection>>3] & (1 << (thing->subsector->mapsection & 7)))) return;

	// [Doruk-Aksoy] UZDoom's mirror flags.
	if (zx::sprites::ComputeMirrorHidesSprite(gl_SpriteView().PortalIsMirror(), (thing->renderflags2 & RF2_INVISIBLEINMIRRORS) != 0,
		(thing->renderflags2 & RF2_ONLYVISIBLEINMIRRORS) != 0)) return;

	// [AK] Unless the sprite's in a horizontal mirror or the local player's using
	// the chasecam, don't render icons above the heads of players being spied on.
	// TODO: Use the ONLYVISIBLEINMIRRORS actor flag from GZDoom when we support it.
	if (!gl_SpriteView().PortalIsMirror())
	{
		if (((players[consoleplayer].cheats & CF_CHASECAM) == false) && (players[consoleplayer].camera != nullptr))
		{
			if ((players[consoleplayer].camera->player != nullptr) && (thing == players[consoleplayer].camera->player->pIcon))
				return;
		}
	}

	// [RH] Interpolate the sprite's position to make it look smooth
	// [AK] Don't do this if the game is supposed to be paused but the console
	// is still interpolated. Otherwise, any moving sprites will appear jittery.
	const fixed_t ticFracToUse = C_ShouldForceInterpolation() ? FRACUNIT : r_TicFrac;
	fixed_t thingx = thing->PrevX + FixedMul (ticFracToUse, thing->x - thing->PrevX);
	fixed_t thingy = thing->PrevY + FixedMul (ticFracToUse, thing->y - thing->PrevY);
	fixed_t thingz = thing->PrevZ + FixedMul (ticFracToUse, thing->z - thing->PrevZ);

	// Too close to the camera. This doesn't look good if it is a sprite.
	if (P_AproxDistance(thingx-viewx, thingy-viewy)<2*FRACUNIT)
	{
		// exclude vertically moving objects from this check.
		if (!(thing->velx==0 && thing->vely==0 && thing->velz!=0))
		{
			if (!gl_FindModelFrame(RUNTIME_TYPE(thing), spritenum, thing->frame, false))
			{
				return;
			}
		}
	}

	// don't draw first frame of a player missile
	const void *const viewActor = gl_SpriteView().ViewActor();
	if (thing->flags&MF_MISSILE && static_cast<AActor *>(thing->target) == viewActor && viewActor != NULL)
	{
		if (P_AproxDistance(thingx-viewx, thingy-viewy) < thing->Speed ) return;
	}

	if (gl_SpriteView().PortalRejectsPoint(thingx, thingy)) return;

	player_t *player=&players[consoleplayer];
	FloatRect r;

	if (sector->sectornum!=thing->Sector->sectornum)
	{
		rendersector=gl_FakeFlat(thing->Sector, &rs, false);
	}
	else
	{
		rendersector=sector;
	}
	

	x = FIXED2FLOAT(thingx);
	z = FIXED2FLOAT(thingz-thing->floorclip);
	y = FIXED2FLOAT(thingy);

	// [RH] Make floatbobbing a renderer-only effect.
	if (thing->flags2 & MF2_FLOATBOB)
	{
		float fz = FIXED2FLOAT(thing->GetBobOffset(r_TicFrac));
		z += fz;
	}
	
	modelframe = gl_FindModelFrame(RUNTIME_TYPE(thing), spritenum, thing->frame, !!(thing->flags & MF_DROPPED));
	if (!modelframe)
	{
		angle_t ang = R_PointToAngle(thingx, thingy);

		bool mirror;
		FTextureID patch = gl_GetActorSpriteFrame(spritenum, thing->frame, ang - thing->angle, thing->renderflags, &mirror);
		if (!patch.isValid()) return;
		int type = thing->renderflags & RF_SPRITETYPEMASK;
		gltexture = FMaterial::ValidateTexture(patch, (type == RF_FACESPRITE), false);
		if (!gltexture) return;

		if (gl.flags & RFL_NPOT_TEXTURE)	// trimming only works if non-power-of-2 textures are supported
		{
			vt = gltexture->GetSpriteVT();
			vb = gltexture->GetSpriteVB();
			gltexture->GetSpriteRect(&r);
			if (mirror)
			{
				r.left=-r.width-r.left;	// mirror the sprite's x-offset
				ul = gltexture->GetSpriteUL();
				ur = gltexture->GetSpriteUR();
			}
			else
			{
				ul = gltexture->GetSpriteUR();
				ur = gltexture->GetSpriteUL();
			}
		}
		else
		{
			vt = gltexture->GetVT();
			vb = gltexture->GetVB();
			gltexture->GetSpriteRect(&r);
			if (mirror)
			{
				r.left=-r.width-r.left;	// mirror the sprite's x-offset
				ul = gltexture->GetUL();
				ur = gltexture->GetUR();
			}
			else
			{
				ul = gltexture->GetUR();
				ur = gltexture->GetUL();
			}
		}

		zx::sprites::ComputeSpriteVFlip((thing->renderflags & RF_YFLIP) != 0, vt, vb);
		r.Scale(FIXED2FLOAT(spritescaleX),FIXED2FLOAT(spritescaleY));
		// [Doruk-Aksoy] uzdoom@7ef6fa97, 5895f9b1, fa467073: a rolled or +SQUAREPIXELS sprite, unless +STRETCHPIXELS, with the map's pixel stretch undone.
		float squareX, squareY;
		if (zx::sprites::ComputeSpriteSquarePixels((thing->renderflags & RF_ROLLSPRITE) != 0, (thing->renderflags2 & RF2_SQUAREPIXELS) != 0,
			(thing->renderflags2 & RF2_STRETCHPIXELS) != 0, glset.pixelstretch, squareX, squareY))
			r.Scale(squareX, squareY);

		float rightfac=-r.left;
		float leftfac=rightfac-r.width;

		z1=z-r.top;
		z2=z1-r.height;

		float spriteheight = FIXED2FLOAT(spritescaleY) * r.height;
		
		// Tests show that this doesn't look good for many decorations and corpses
		// [RK] tests also show this looks terrible for floatbob items
		if (spriteheight > 0 && r_spriteclip > 0 && !(thing->flags2 & MF2_FLOATBOB) && (thing->renderflags & RF_SPRITETYPEMASK) == RF_FACESPRITE)
		{
			PerformSpriteClipAdjustment(thing, thingx, thingy, spriteheight);
		}

		float viewvecX;
		float viewvecY;
		switch (thing->renderflags & RF_SPRITETYPEMASK)
		{
		case RF_FACESPRITE:
			gl_SpriteView().ViewVector(viewvecX, viewvecY);

			x1 = x - viewvecY*leftfac;
			x2 = x - viewvecY*rightfac;
			y1 = y + viewvecX*leftfac;
			y2 = y + viewvecX*rightfac;
			break;

		case RF_WALLSPRITE:
			viewvecX = FIXED2FLOAT(finecosine[thing->angle >> ANGLETOFINESHIFT]);
			viewvecY = FIXED2FLOAT(finesine[thing->angle >> ANGLETOFINESHIFT]);

			x1 = x + viewvecY*leftfac;
			x2 = x + viewvecY*rightfac;
			y1 = y - viewvecX*leftfac;
			y2 = y - viewvecX*rightfac;
			break;
		}
	}
	else 
	{
		x1 = x2 = x;
		y1 = y2 = y;
		z1 = z2 = z;
		gltexture=NULL;
	}

	depth = (int)(DMulScale20 (thing->x-viewx, viewtancos, thing->y-viewy, viewtansin));

	// light calculation

	bool enhancedvision=false;

	// allow disabling of the fullbright flag by a brightmap definition
	// (e.g. to do the gun flashes of Doom's zombies correctly.
	fullbright = (thing->flags5 & MF5_BRIGHT) ||
		((thing->renderflags & RF_FULLBRIGHT) && (!gltexture || !gltexture->tex->gl_info.bDisableFullbright));

	lightlevel=fullbright? 255 : 
		gl_ClampLight(rendersector->GetTexture(sector_t::ceiling) == skyflatnum ? 
			rendersector->GetCeilingLight() : rendersector->GetFloorLight());
	foglevel = (BYTE)clamp<short>(rendersector->lightlevel, 0, 255);

	lightlevel = (byte)gl_CheckSpriteGlow(rendersector, lightlevel, thingx, thingy, thingz);

	ThingColor = (thing->RenderStyle.Flags & STYLEF_ColorIsFixed) ? thing->Ext().fillcolor : 0xffffff;
	ThingColor.a = 255;
	RenderStyle = thing->RenderStyle;

	// colormap stuff is a little more complicated here...
	if (gl_fixedcolormap) 
	{
		if ((r_enhanced_nv_stealth > 0 && gl_fixedcolormap == CM_LITE)		// Infrared powerup only
			|| (r_enhanced_nv_stealth == 2 && gl_fixedcolormap >= CM_TORCH)// Also torches
			|| (r_enhanced_nv_stealth == 3))								// Any fixed colormap
			enhancedvision=true;

		Colormap.Clear();

		if (gl_fixedcolormap==CM_LITE)
		{
			if (r_enhanced_nightvision &&
				(thing->IsKindOf(RUNTIME_CLASS(AInventory)) || thing->flags3&MF3_ISMONSTER || thing->flags&MF_MISSILE || thing->flags&MF_CORPSE))
			{
				RenderStyle.Flags |= STYLEF_InvertSource;
			}
		}
	}
	else 
	{
		Colormap=rendersector->ColorMap;
		if (fullbright)
		{
			if (rendersector == &sectors[rendersector->sectornum] || in_area != area_below)	
				// under water areas keep their color for fullbright objects
			{
				// Only make the light white but keep everything else (fog, desaturation and Boom colormap.)
				Colormap.LightColor.r=
				Colormap.LightColor.g=
				Colormap.LightColor.b=0xff;
			}
			else
			{
				Colormap.LightColor.r = (3*Colormap.LightColor.r + 0xff)/4;
				Colormap.LightColor.g = (3*Colormap.LightColor.g + 0xff)/4;
				Colormap.LightColor.b = (3*Colormap.LightColor.b + 0xff)/4;
			}
		}
		else if (glset.nocoloredspritelighting)
		{
			Colormap.Decolorize();
		}
		// [BB] This makes sure that actors, which have FixedColormap set, are renderes accordingly.
		// For example a player using a doom sphere is rendered red for the other players.
		// [rc4l] ZX_TODO_FIXEDCOLORMAP: see PutSprite above.
		//if ( thing->FixedColormap != NOFIXEDCOLORMAP )
		//{
		//	Colormap.colormap = CM_FIRSTSPECIALCOLORMAP + thing->FixedColormap;
		//}
	}

	translation=thing->Translation;

	OverrideShader = -1;
	trans = FIXED2FLOAT(thing->alpha);
	hw_styleflags = STYLEHW_Normal;

	if (RenderStyle.BlendOp >= STYLEOP_Fuzz && RenderStyle.BlendOp <= STYLEOP_FuzzOrRevSub)
	{
		RenderStyle.CheckFuzz();
		if (RenderStyle.BlendOp == STYLEOP_Fuzz)
		{
			if (r_fuzztype != 0)
			{
				// Todo: implement shader selection here
				RenderStyle = LegacyRenderStyles[STYLE_Translucent];
				OverrideShader = r_fuzztype + 4;
				trans = 0.99f;	// trans may not be 1 here
				hw_styleflags |= STYLEHW_NoAlphaTest;
			}
			else
			{
				RenderStyle.BlendOp = STYLEOP_Shadow;
			}
		}
	}

	if (RenderStyle.Flags & STYLEF_TransSoulsAlpha)
	{
		trans = transsouls;
	}
	else if (RenderStyle.Flags & STYLEF_Alpha1)
	{
		trans = 1.f;
	}
	// [Doruk-Aksoy] uzdoom@01f88cfb, 72791b33: r_vanillatrans drops a ZDOOMTRANS actor's translucency, additive or not.
	if (zx::decorateuzdoom::VanillaTransSolid(thing->GetClass(), (thing->renderflags & RF_ZDOOMTRANS) != 0))
	{
		trans = 1.f;
		RenderStyle.BlendOp = STYLEOP_Add;
		RenderStyle.SrcAlpha = STYLEALPHA_One;
		RenderStyle.DestAlpha = STYLEALPHA_Zero;
	}

	if (trans >= 1.f-FLT_EPSILON && RenderStyle.BlendOp != STYLEOP_Shadow && (
			(RenderStyle.SrcAlpha == STYLEALPHA_One && RenderStyle.DestAlpha == STYLEALPHA_Zero) ||
			(RenderStyle.SrcAlpha == STYLEALPHA_Src && RenderStyle.DestAlpha == STYLEALPHA_InvSrc)
			))
	{
		// This is a non-translucent sprite (i.e. STYLE_Normal or equivalent)
		trans=1.f;
		

		// [Doruk-Aksoy] uzdoom@ceaa0407: a sprite turned to face the camera is never blended either.
		if (!r_sprite_blend || modelframe || GLSprite_FacesCamera(thing))
		{
			RenderStyle.SrcAlpha = STYLEALPHA_One;
			RenderStyle.DestAlpha = STYLEALPHA_Zero;
			hw_styleflags = STYLEHW_Solid;
		}
		else
		{
			RenderStyle.SrcAlpha = STYLEALPHA_Src;
			RenderStyle.DestAlpha = STYLEALPHA_InvSrc;
		}


	}
	if ((gltexture && gltexture->GetTransparent()) || (RenderStyle.Flags & STYLEF_RedIsAlpha))
	{
		if (hw_styleflags == STYLEHW_Solid)
		{
			RenderStyle.SrcAlpha = STYLEALPHA_Src;
			RenderStyle.DestAlpha = STYLEALPHA_InvSrc;
		}
		hw_styleflags = STYLEHW_NoAlphaTest;
 	}

	if (enhancedvision && r_enhanced_nightvision)
	{
		if (RenderStyle.BlendOp == STYLEOP_Shadow)
		{
			// enhanced vision makes them more visible!
			trans=0.5f;
			FRenderStyle rs = RenderStyle;
			RenderStyle = STYLE_Translucent;
			RenderStyle.Flags = rs.Flags;	// Flags must be preserved, at this point it can only be STYLEF_InvertSource
		}
		else if (thing->flags & MF_STEALTH)	
		{
			// enhanced vision overcomes stealth!
			if (trans < 0.5f) trans = 0.5f;
		}
	}

	if (trans==0.0f) return;

	// end of light calculation

	actor=thing;
	index = gl_SpriteView().NextSpriteIndex();
	particle=NULL;
	
	const bool drawWithXYBillboard = ( !(actor->renderflags & RF_FORCEYBILLBOARD)
									   && (actor->renderflags & RF_SPRITETYPEMASK) == RF_FACESPRITE
									   && players[consoleplayer].camera
									   && (r_billboard_mode == 1 || actor->renderflags & RF_FORCEXYBILLBOARD ) );


	if (drawWithXYBillboard || modelframe)
	{
		if (!gl_fixedcolormap && !fullbright) SetSpriteColor(actor->Sector, actor->y + (actor->height>>1));
		PutSprite(hw_styleflags != STYLEHW_Solid);
	}
	else if (thing->Sector->e->XFloor.lightlist.Size()==0 || gl_fixedcolormap || fullbright) 
	{
		PutSprite(hw_styleflags != STYLEHW_Solid);
	}
	else
	{
		SplitSprite(thing->Sector, hw_styleflags != STYLEHW_Solid);
	}
	rendered_sprites++;
}


//==========================================================================
//
// 
//
//==========================================================================

void GLSprite::ProcessParticle (particle_t *particle, sector_t *sector)//, int shade, int fakeside)
{
	if (gl_SpriteView().PortalRejectsPoint(particle->x, particle->y)) return;

	player_t *player=&players[consoleplayer];
	
	if (particle->alpha <= 0) return;   // [Doruk-Aksoy] A float alpha now, as UZDoom's

	lightlevel = gl_ClampLight(sector->GetTexture(sector_t::ceiling) == skyflatnum ? 
		sector->GetCeilingLight() : sector->GetFloorLight());
	foglevel = sector->lightlevel;

	if (gl_fixedcolormap) 
	{
		Colormap.Clear();
	}
	else if (!particle->bright)
	{
		TArray<lightlist_t> & lightlist=sector->e->XFloor.lightlist;
		int lightbottom;

		Colormap = sector->ColorMap;
		for(unsigned int i=0;i<lightlist.Size();i++)
		{
			if (i<lightlist.Size()-1) lightbottom = (int)(lightlist[i+1].plane.ZatPoint(particle->x,particle->y));
			else lightbottom = (int)(sector->floorplane.ZatPoint(particle->x,particle->y));

			if (lightbottom < particle->y)
			{
				lightlevel = *lightlist[i].p_lightlevel;
				Colormap.LightColor = (lightlist[i].extra_colormap)->Color;
				break;
			}
		}
	}
	else
	{
		lightlevel = 255;
		Colormap = sector->ColorMap;
		Colormap.ClearColor();
	}

	trans=particle->alpha;
	RenderStyle = STYLE_Translucent;
	OverrideShader = 0;

	ThingColor = particle->color;
	ThingColor.a = 255;

	modelframe=NULL;
	gltexture=NULL;

	// [BB] Load the texture for round or smooth particles
	if (r_particles_style)
	{
		FTexture *lump = zx::materials::ParticleTexture(r_particles_style);

		if (lump != NULL)
		{
			gltexture = FMaterial::ValidateTexture(lump, true);
			translation = 0;

			ul = gltexture->GetUL();
			ur = gltexture->GetUR();
			vt = gltexture->GetVT();
			vb = gltexture->GetVB();
			FloatRect r;
			gltexture->GetSpriteRect(&r);
		}
	}

	x= FIXED2FLOAT(particle->x);
	y= FIXED2FLOAT(particle->y);
	z= FIXED2FLOAT(particle->z);
	
	float scalefac=particle->size/4.0f;
	// [BB] The smooth particles are smaller than the other ones. Compensate for this here.
	if (r_particles_style==2)
		scalefac *= 1.7;

	float viewvecX, viewvecY;
	gl_SpriteView().ViewVector(viewvecX, viewvecY);

	x1=x+viewvecY*scalefac;
	x2=x-viewvecY*scalefac;
	y1=y-viewvecX*scalefac;
	y2=y+viewvecX*scalefac;
	z1=z-scalefac;
	z2=z+scalefac;

	depth = (int)(DMulScale20 (particle->x-viewx, viewtancos, particle->y-viewy, viewtansin));

	actor=NULL;
	this->particle=particle;
	
	// [BB] Translucent particles have to be rendered without the alpha test.
	if (r_particles_style != 2 && trans>=1.0f-FLT_EPSILON) hw_styleflags = STYLEHW_Solid;
	else hw_styleflags = STYLEHW_NoAlphaTest;

	PutSprite(hw_styleflags != STYLEHW_Solid);
	rendered_sprites++;
}



