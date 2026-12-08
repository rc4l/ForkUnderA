// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] A sprite's render style as GLSprite::Process settles it, and the blend the backend draws it with.

#ifndef ZX_SPRITESTYLE_COMPUTE_H
#define ZX_SPRITESTYLE_COMPUTE_H

namespace zx { namespace sprites {

// [rc4l] The engine's ERenderOp, ERenderAlpha and ERenderFlags values this reads (spritebuild.cpp asserts they match).
enum { kOpNone = 0, kOpAdd = 1, kOpSub = 2, kOpRevSub = 3, kOpFuzz = 4, kOpShadow = 8 };
enum { kAlphaZero = 0, kAlphaOne = 1, kAlphaSrc = 2, kAlphaInvSrc = 3 };
// [Doruk-Aksoy] uzdoom@211a7f2569's colour factors, which only the hardware renderer draws.
enum { kAlphaSrcCol = 4, kAlphaInvSrcCol = 5, kAlphaDstCol = 6, kAlphaInvDstCol = 7 };
enum { kFlagTransSouls = 1, kFlagAlpha1 = 2, kFlagRedIsAlpha = 4, kFlagFadeToBlack = 64 };
// [rc4l] GLSprite's HWRenderStyle.
enum { kHwNormal = 0, kHwSolid = 1, kHwNoAlphaTest = 2 };

struct SpriteStyle
{
	int blendOp, srcAlpha, destAlpha, flags;
};

// [rc4l] What decides the style besides the actor's own: the cvars GL reads and the frame it draws.
struct SpriteStyleIn
{
	SpriteStyle style;         // [rc4l] the actor's, after FRenderStyle::CheckFuzz for a fuzz style
	float alpha;               // [rc4l] the actor's alpha, 0..1
	float transSouls;          // [rc4l] transsouls
	int   fuzzType;            // [rc4l] r_fuzztype
	bool  spriteBlend;         // [rc4l] r_sprite_blend
	bool  model;               // [rc4l] drawn as a model
	bool  faceCamera = false;  // [Doruk-Aksoy] turned to face the camera, which UZDoom never blends (uzdoom@ceaa0407)
	bool  vanillaSolid = false; // [Doruk-Aksoy] a ZDOOMTRANS actor r_vanillatrans draws opaque (uzdoom@01f88cfb)
	bool  textureTransparent;  // [rc4l] the frame's texture has translucent texels
	bool  enhancedVision;      // [rc4l] r_enhanced_nightvision with a fixed colormap that reveals this
	bool  stealth;             // [rc4l] MF_STEALTH
	SpriteStyle translucent;   // [rc4l] LegacyRenderStyles[STYLE_Translucent]
};

struct SpriteStyleOut
{
	SpriteStyle style;
	float trans;
	int   hw;                  // [rc4l] kHw*
	int   overrideShader;      // [rc4l] -1, or the fuzz shader GL swaps in
};

// [rc4l] The style, alpha and alpha-test choice GLSprite::Process makes; trans 0 means GL draws nothing.
SpriteStyleOut ComputeSpriteStyle(const SpriteStyleIn &in);

struct WeaponStyleOut
{
	SpriteStyle style;
	float trans;
	bool noBright;   // [rc4l] a fuzz style is never drawn fullbright
	bool fuzzShader; // [rc4l] it was a fuzz style and r_fuzztype draws it with a fuzz shader, as GL's OverrideShader
};

// [rc4l] DrawPlayerSprites' style and alpha: the sprites' fuzz, transsouls and alpha1 rules without their solid-sprite normalisation; `fuzzStyle` is whether the style was a fuzz one before FRenderStyle::CheckFuzz settled `style`.
WeaponStyleOut ComputeWeaponStyle(const SpriteStyle &style, bool fuzzStyle, float alpha, float transSouls, int fuzzType, const SpriteStyle &translucent);

// [rc4l] The backend's blends: opaque or alpha-tested, translucent, additive, fuzz, and GL_FUNC_REVERSE_SUBTRACT's and GL_FUNC_SUBTRACT's, the screen less the sprite and the sprite less the screen.
enum { kBlendOpaque = 0, kBlendTranslucent = 1, kBlendAdditive = 2, kBlendFuzz = 3, kBlendRevSubtract = 4, kBlendSubtract = 5,
// [Doruk-Aksoy] UZDoom's colour styles: Multiply, InverseMultiply, ColorBlend, a translucent Source and ColorAdd, each its own GL blend.
       kBlendMultiply = 6, kBlendInvMultiply = 7, kBlendColorBlend = 8, kBlendSource = 9, kBlendColorAdd = 10 };

// [rc4l] The backend's blend (a kBlend* value) for a resolved style, for sprites, the weapon and decals alike; every op from fuzz up is GL's DST_COLOR fallback, as gl_GetRenderStyle has no equation for them.
// [Doruk-Aksoy] A colour style takes its own blend at any alpha, and Source's (one, zero) one only below full alpha, where GL draws it in the translucent pass rather than solid.
int ComputeSpriteBlendMode(int blendOp, int srcAlpha, int destAlpha, float trans);

// [rc4l] Which faces of a model GL culls: none, or the back ones with its front faces clockwise (a world model) or counter-clockwise (a HUD model).
enum { kCullNone = 0, kCullFrontClockwise = 1, kCullFrontCounterClockwise = 2 };

// [Doruk-Aksoy] MODELDEF's culling flags as ComputeModelCull takes them: DONTCULLBACKFACES and FORCECULLBACKFACES.
enum { kModelDontCull = 1, kModelForceCull = 2 };

// [rc4l] gl_RenderModel's and gl_RenderHUDModel's culling, which covers every actor not in exactly STYLE_Normal to hide the far side GL cannot sort.
// [Doruk-Aksoy] `modelCull` (kModel* bits) forces it on for any model or, on a world model only, turns it off.
int ComputeModelCull(bool normalStyle, bool hud, int modelCull);

// [rc4l] The blend op GL draws a model with: Draw turns a subtract model's op to fuzz only after it set the blend, so fuzz there means the actor's own op.
int ComputeModelBlendOp(int drawOp, int actorOp, int fuzzOp);

// [rc4l] What GLSprite::Draw sets for a resolved style besides its blend.
struct SpriteDrawLook
{
	bool  additiveFog;   // [rc4l] fogged toward black: a shadow, an additive style or one that fades to black
	bool  shadow;        // [rc4l] drawn in kShadowColor rather than its light
	bool  fogLayer;      // [rc4l] a subtract sprite in coloured fog, drawn without fog and then GL's CM_FOGLAYER pass over it
	float alpha;
};

// [rc4l] The look of something drawn plainly at `alpha`: no black fog, no shadow colour, no fog layer.
SpriteDrawLook ComputePlainDrawLook(float alpha);

// [rc4l] The grey GL draws a shadow in.
const float kShadowColor = 0.2f;

// [rc4l] GLSprite::Draw's translucent setup for `style` at alpha `trans`: a shadow is 0.44 alpha, thinned in coloured fog by the fog's density over its distance from the eye; a model is never given the fog layer.
// [Doruk-Aksoy] fogDensity is UZDoom's GetFogDensity for the sprite's light and colormap, as a whole number as UZDoom keeps it.
SpriteDrawLook ComputeSpriteDrawLook(const SpriteStyle &style, float trans, bool blackFog, int fogDensity, float dist, bool model);

// [rc4l] What GLSprite::Draw's allowcolorblending reads of an actor besides its style.
struct ColorBlendIn
{
	bool enabled;              // [rc4l] r_usecolorblending
	bool fixedColormap;        // [rc4l] a fixed colormap is on
	bool sprite;               // [rc4l] drawn from a sprite texture, which a model is not
	bool fullbright;
	bool textureTransparent;   // [rc4l] the frame's texture has translucent texels
};

// [rc4l] gl_GetRenderStyle's colour blending: an opaque additive style (source alpha onto one) that blends by the source's own colour instead, colour squared onto the screen, when ColorBlendIn allows it.
bool ComputeColorBlending(const SpriteStyle &style, float trans, const ColorBlendIn &in);

// [rc4l] ProcessParticle's alpha test: a fully opaque particle that is not a smooth one (r_particles_style 2).
bool ComputeParticleAlphaTested(int particlesStyle, float trans);

// [Doruk-Aksoy] Whether a particle's picture takes a sprite's see-through border: a round or smooth one does, a square (style 0) stays solid to its edges as UZDoom's untextured square is.
bool ComputeParticleTextureExpanded(int particlesStyle);

// [Doruk-Aksoy] Half a particle quad's reach from its centre, as UZDoom's ProcessParticle sizes it: dx along x, dy along y, dz up and down.
struct ParticleExtents
{
	float dx, dy, dz;
};

// [Doruk-Aksoy] uzdoom@fc0855fac7's size per style (square 1/7, round 1.3/7, smooth 2.5/7) and uzdoom@cf8a04c457's square-pixel shrink, for the view vector (viewX, viewY).
ParticleExtents ComputeParticleExtents(float size, int particlesStyle, float pixelStretch, float viewX, float viewY);

}} // namespace zx::sprites

#endif // ZX_SPRITESTYLE_COMPUTE_H
