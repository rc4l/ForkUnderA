// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The world pass's pipelines, one per fragment stage and fixed-function state the level, its sprites and its decals draw with, and which one a draw takes.

#ifndef ZX_WORLDPIPELINES_COMPUTE_H
#define ZX_WORLDPIPELINES_COMPUTE_H

namespace zx { namespace hwrender {

// [rc4l] Every world pipeline, in the order they are built and bound.
enum WorldPipeline
{
	kWpOpaque, kWpMasked, kWpTrans, kWpAdd,          // [rc4l] the level's surfaces, culled as fua_dg_cull says
	kWpMaskedNoCull, kWpTransNoCull, kWpAddNoCull,   // [rc4l] sprites and models, never culled, since a billboard's winding is not promised
	kWpMaskedDecal, kWpTransDecal, kWpAddDecal,      // [rc4l] decals, never culled and depth-biased onto their wall as GL's glPolygonOffset(-1, -128)
	kWpTransRedAlpha, kWpAddRedAlpha,                // [rc4l] shaded decals, whose texture's red channel is their coverage
	kWpMaskedGBuffer,                                // [rc4l] the masked world writing its normals for the decal pass
	kWpRevSubNoCull, kWpSubNoCull,                   // [rc4l] sprites in the subtract styles, the screen less the sprite and the sprite less the screen
	kWpFuzzNoCull, kWpFuzzDecal,                     // [rc4l] shadows and fuzzy decals, the screen multiplied by the source
	kWpTransHud, kWpAddHud, kWpFuzzHud, kWpRevSubHud, kWpSubHud,   // [rc4l] a blended HUD model, writing depth as GL's HUD step does so it hides its own far side
	kWpMultiplyNoCull, kWpInvMultiplyNoCull, kWpColorBlendNoCull, kWpSourceNoCull, kWpColorAddNoCull,   // [Doruk-Aksoy] sprites and models in UZDoom's colour styles
	kWpMultiplyHud, kWpInvMultiplyHud, kWpColorBlendHud, kWpSourceHud, kWpColorAddHud,                  // [Doruk-Aksoy] and HUD models in them
	kWpTransSolid,                                   // [Doruk-Aksoy] a reflective plane's translucent surface over its reflection, writing depth as the two together hide what is behind them
	kWorldPipelines
};

// [rc4l] The fragment stages they are built from (dgscene_glsl.h).
enum { kWpStageOpaque, kWpStageMasked, kWpStageTrans, kWpStageRedAlpha, kWpStageGBuffer };

// [rc4l] Their blends: none, which writes depth, source alpha over, source alpha added, source alpha taken from the screen or the screen from it, and GL's DST_COLOR / ONE_MINUS_SRC_ALPHA fuzz fallback.
// [Doruk-Aksoy] kWpBlendPremul is a colour already multiplied by its alpha over the screen, which draws translucent and additive alike (fua_dg_premulblend).
// [Doruk-Aksoy] Then UZDoom's colour styles as GL blends them: the screen times the source, times its inverse, the source over the screen by its own colour, the source alone, and the source times itself added.
enum { kWpBlendNone, kWpBlendAlpha, kWpBlendAdd, kWpBlendRevSub, kWpBlendSub, kWpBlendFuzz, kWpBlendPremul,
       kWpBlendMultiply, kWpBlendInvMultiply, kWpBlendColorBlend, kWpBlendSource, kWpBlendColorAdd, kWpBlends };

struct WorldPipelineDesc
{
	const char *name;
	int  stage;       // [rc4l] a kWpStage* value
	int  blend;       // [rc4l] a kWpBlend* value; anything blended writes no depth unless depthWrite says so
	bool level;       // [rc4l] draws the level's own surfaces, which take fua_dg_cull's culling; the others draw the dynamic stream
	bool depthBias;   // [rc4l] a decal's
	bool depthWrite;  // [rc4l] blended and still writing depth, a HUD model's or a reflective plane's
};

// [rc4l] What `pipeline` (a WorldPipeline) is built with.
WorldPipelineDesc ComputeWorldPipelineDesc(int pipeline);

// [Doruk-Aksoy] uzdoom@62afe5f0 hw_drawinfo.cpp RenderScene (DF_LEqual): whether `pipeline` also draws over a depth equal to its own, as the level's translucent surfaces do, such as a second layer on a reflective plane, whose depth is written.
bool ComputeWorldPipelineDrawsAtEqual(int pipeline);

// [Doruk-Aksoy] Whether a surface in blend mode `blendMode` is painted over its reflection with kWpTransSolid ahead of the translucent pass: a reflective plane's translucent one, an additive one staying in that pass.
bool ComputePaintsSolid(bool reflective, int blendMode);

// [Doruk-Aksoy] Whether `pipeline` draws a GLDEFS shader's pieces with that shader's own program: every one but the red-alpha decals', whose stage never samples through fuaSurfaceTexel.
bool ComputeWorldPipelineTakesUserShader(int pipeline);

// [Doruk-Aksoy] Whether a level's set-up makes every GLDEFS shader's twin of `pipeline` ahead, for the sprites, models and weapons it may spawn: the dynamic masked, translucent and additive ones, which all but decals, subtract styles and HUD models take.
bool ComputeDynamicUserPrewarm(int pipeline);

// [Doruk-Aksoy] The 2D layer's counterpart: every GLDEFS shader's alpha-blended and additive 2D twins (modes 0 and 1, the blends a HudMessage draws with) are made ahead, in the frame's format (slot 0) and, under the 16-bit scene, the scene's (slot 1).
bool ComputeUser2DPrewarm(int mode, int slot, bool scene16);

// [rc4l] A level batch's pipeline from its blend mode (MeshPiece::blendMode): 0 masked, 2 additive, anything else translucent.
int ComputeBatchPipeline(int blendMode);

// [rc4l] A sprite's, model's or decal's pipeline in the translucent pass, from its blend mode (2 additive, 3 fuzz, 4 and 5 the subtract styles, 6 to 10 the colour styles), whether its texture is a red-channel mask, whether it is a decal and whether it is a HUD model's; DECALDEF has no subtract style, so a decal never asks for one.
int ComputeDynamicPipeline(int blendMode, bool redAlpha, bool depthBias, bool hud);

// [Doruk-Aksoy] Under `premul` (fua_dg_premulblend) a plain additive sprite's pipeline is the premultiplied translucent one; a GLDEFS-shaded one (userShader 0 or more) and every other keeps its own.
int ComputePremulPipeline(int pipeline, bool premul, int userShader);

// [rc4l] A blend's source and destination factors and its operation, apart from any graphics API.
enum { kBlendFactorSrcAlpha, kBlendFactorInvSrcAlpha, kBlendFactorOne, kBlendFactorDestColor,
       kBlendFactorZero, kBlendFactorSrcColor, kBlendFactorInvSrcColor, kBlendFactorInvDestColor };
enum { kBlendOpAdd, kBlendOpSubtract, kBlendOpRevSubtract };
struct BlendEquation { int src, dst, op; };

// [rc4l] GL's blend for a kWpBlend* value: the source's alpha over the screen, added whole for additive and the subtract styles, and fuzz as GL's DST_COLOR fallback, the screen times the source plus what the source leaves of it.
BlendEquation ComputeBlendEquation(int blend);

// [rc4l] The kWpBlend* a projected decal's pass draws with: fuzz's fallback, additive, or alpha over.
int ComputeDecalPassBlend(bool fuzzPass, bool additivePass);

// [Doruk-Aksoy] The first pipeline before `pipeline` whose binding it can take (`compatible(earlier)`), or -1 for one that needs its own; the world's 32 pipelines take 2 layouts between them.
template <class Compatible> int ComputeSharedWorldBinding(int pipeline, Compatible compatible)
{
	for (int earlier = 0; earlier < pipeline; earlier++)
		if (compatible(earlier)) return earlier;
	return -1;
}

}} // namespace zx::hwrender

#endif // ZX_WORLDPIPELINES_COMPUTE_H
