// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/sprites/computation/spritestyle_compute.h"

#include <gtest/gtest.h>

#include <math.h>

using namespace zx::sprites;

namespace {

const SpriteStyle kNormal = { kOpAdd, kAlphaSrc, kAlphaInvSrc, 0 };
const SpriteStyle kTranslucent = { kOpAdd, kAlphaSrc, kAlphaInvSrc, 0 };

SpriteStyleIn In(SpriteStyle s, float alpha = 1.f)
{
	SpriteStyleIn in = {};
	in.style = s;
	in.alpha = alpha;
	in.transSouls = 0.66f;
	in.spriteBlend = false;
	in.translucent = kTranslucent;
	return in;
}

} // namespace

TEST(SpriteStyle, AnOpaqueSpriteIsDrawnSolidUnlessSpriteBlendIsOn)
{
	SpriteStyleOut o = ComputeSpriteStyle(In(kNormal));
	EXPECT_EQ(o.trans, 1.f);
	EXPECT_EQ(o.hw, kHwSolid);
	EXPECT_EQ(o.style.srcAlpha, kAlphaOne);
	EXPECT_EQ(o.style.destAlpha, kAlphaZero);
	SpriteStyleIn in = In(kNormal);
	in.spriteBlend = true;
	o = ComputeSpriteStyle(in);
	EXPECT_EQ(o.hw, kHwNormal);
	EXPECT_EQ(o.style.srcAlpha, kAlphaSrc);
	in.model = true;   // [rc4l] a model is always solid
	EXPECT_EQ(ComputeSpriteStyle(in).hw, kHwSolid);
	// [Doruk-Aksoy] uzdoom@ceaa0407: as is a sprite turned to face the camera.
	in.model = false;
	in.faceCamera = true;
	EXPECT_EQ(ComputeSpriteStyle(in).hw, kHwSolid);
	const SpriteStyle oneZero = { kOpAdd, kAlphaOne, kAlphaZero, 0 };
	EXPECT_EQ(ComputeSpriteStyle(In(oneZero)).hw, kHwSolid);
}

TEST(SpriteStyle, TranslucencyComesFromAlphaTranssoulsOrAlpha1)
{
	SpriteStyleOut o = ComputeSpriteStyle(In(kNormal, 0.5f));
	EXPECT_EQ(o.trans, 0.5f);
	EXPECT_EQ(o.hw, kHwNormal);
	SpriteStyle souls = kNormal; souls.flags = kFlagTransSouls;
	EXPECT_EQ(ComputeSpriteStyle(In(souls, 0.2f)).trans, 0.66f);
	SpriteStyle one = kNormal; one.flags = kFlagAlpha1;
	EXPECT_EQ(ComputeSpriteStyle(In(one, 0.2f)).trans, 1.f);
}

TEST(SpriteStyle, AVanillaSolidSpriteDropsItsTranslucencyAndAdditiveBlend)
{
	// [Doruk-Aksoy] uzdoom@01f88cfb, 89b372cb: half-translucent and additive sprites both draw opaque.
	SpriteStyleIn in = In(kTranslucent, 0.5f);
	in.vanillaSolid = true;
	SpriteStyleOut o = ComputeSpriteStyle(in);
	EXPECT_EQ(o.trans, 1.f);
	EXPECT_EQ(o.hw, kHwSolid);
	EXPECT_EQ(o.style.srcAlpha, kAlphaOne);
	EXPECT_EQ(o.style.destAlpha, kAlphaZero);
	const SpriteStyle additive = { kOpAdd, kAlphaSrc, kAlphaOne, 0 };
	in = In(additive, 0.6f);
	EXPECT_EQ(ComputeSpriteStyle(in).style.destAlpha, kAlphaOne);
	in.vanillaSolid = true;
	o = ComputeSpriteStyle(in);
	EXPECT_EQ(o.style.destAlpha, kAlphaZero);
	EXPECT_EQ(o.hw, kHwSolid);
}

TEST(SpriteStyle, FuzzIsAShadowOrTheFuzzShader)
{
	const SpriteStyle fuzz = { kOpFuzz, kAlphaSrc, kAlphaInvSrc, 0 };
	SpriteStyleOut o = ComputeSpriteStyle(In(fuzz));
	EXPECT_EQ(o.style.blendOp, kOpShadow);
	EXPECT_EQ(o.overrideShader, -1);
	SpriteStyleIn in = In(fuzz);
	in.fuzzType = 2;
	o = ComputeSpriteStyle(in);
	EXPECT_EQ(o.style.blendOp, kOpAdd);
	EXPECT_EQ(o.overrideShader, 6);
	EXPECT_EQ(o.trans, 0.99f);
	EXPECT_EQ(o.hw, kHwNoAlphaTest);
}

TEST(SpriteStyle, TranslucentTexelsOrRedAlphaTurnTheAlphaTestOff)
{
	SpriteStyleIn in = In(kNormal);
	in.textureTransparent = true;
	SpriteStyleOut o = ComputeSpriteStyle(in);
	EXPECT_EQ(o.hw, kHwNoAlphaTest);
	EXPECT_EQ(o.style.srcAlpha, kAlphaSrc);   // [rc4l] a solid one goes back to blending
	EXPECT_EQ(o.style.destAlpha, kAlphaInvSrc);
	SpriteStyle red = { kOpAdd, kAlphaSrc, kAlphaOne, kFlagRedIsAlpha };
	o = ComputeSpriteStyle(In(red, 0.5f));
	EXPECT_EQ(o.hw, kHwNoAlphaTest);
	EXPECT_EQ(o.style.destAlpha, kAlphaOne);
}

TEST(SpriteStyle, EnhancedVisionRevealsShadowsAndStealth)
{
	const SpriteStyle shadow = { kOpShadow, kAlphaSrc, kAlphaInvSrc, 16 };
	SpriteStyleIn in = In(shadow);
	in.enhancedVision = true;
	SpriteStyleOut o = ComputeSpriteStyle(in);
	EXPECT_EQ(o.trans, 0.5f);
	EXPECT_EQ(o.style.blendOp, kOpAdd);
	EXPECT_EQ(o.style.flags, 16);   // [rc4l] only the flags survive
	in = In(kNormal, 0.1f);
	in.enhancedVision = true;
	in.stealth = true;
	EXPECT_EQ(ComputeSpriteStyle(in).trans, 0.5f);
	in.stealth = false;
	EXPECT_EQ(ComputeSpriteStyle(in).trans, 0.1f);
	in = In(kNormal, 0.8f);
	in.enhancedVision = true;
	in.stealth = true;
	EXPECT_EQ(ComputeSpriteStyle(in).trans, 0.8f);
}

TEST(SpriteStyle, OnlyAnOpaqueParticleThatIsNotSmoothIsAlphaTested)
{
	EXPECT_TRUE(ComputeParticleAlphaTested(1, 1.f));
	EXPECT_FALSE(ComputeParticleAlphaTested(2, 1.f));
	EXPECT_FALSE(ComputeParticleAlphaTested(0, 0.5f));
}

// [Doruk-Aksoy] A square particle with the sprite border would draw a smaller, soft-edged square than UZDoom's solid one.
TEST(SpriteStyle, ASquareParticleKeepsItsEdgesWhereRoundAndSmoothOnesTakeTheBorder)
{
	EXPECT_FALSE(ComputeParticleTextureExpanded(0));
	EXPECT_TRUE(ComputeParticleTextureExpanded(1));
	EXPECT_TRUE(ComputeParticleTextureExpanded(2));
}

// [Doruk-Aksoy] Old GL's size/4 drew a square particle 1.75 times UZDoom's.
TEST(SpriteStyle, AParticleIsSizedPerStyleAsUZDoomSizesIt)
{
	EXPECT_FLOAT_EQ(ComputeParticleExtents(7.f, 0, 1.f, 0.f, 1.f).dz, 1.f);
	EXPECT_FLOAT_EQ(ComputeParticleExtents(7.f, 1, 1.f, 0.f, 1.f).dz, 1.3f);
	EXPECT_FLOAT_EQ(ComputeParticleExtents(7.f, 2, 1.f, 0.f, 1.f).dz, 2.5f);
	EXPECT_FLOAT_EQ(ComputeParticleExtents(7.f, 5, 1.f, 0.f, 1.f).dz, 1.f);
}

// [Doruk-Aksoy] Its width runs across the view, the y reach stretched and the whole shrunk by the root of the stretch.
TEST(SpriteStyle, AParticleSpansAcrossTheViewAndShrinksForStretchedPixels)
{
	const ParticleExtents flat = ComputeParticleExtents(7.f, 0, 1.f, 0.6f, 0.8f);
	EXPECT_FLOAT_EQ(flat.dx, 0.8f);
	EXPECT_FLOAT_EQ(flat.dy, 0.6f);
	const ParticleExtents tall = ComputeParticleExtents(7.f, 0, 1.2f, 1.f, 0.f);
	EXPECT_FLOAT_EQ(tall.dz, 1.f / sqrtf(1.2f));
	EXPECT_FLOAT_EQ(tall.dy, 1.2f / sqrtf(1.2f));
	EXPECT_FLOAT_EQ(tall.dx, 0.f);
}

TEST(SpriteStyle, BlendModesAsTheBackendDrawsThem)
{
	EXPECT_EQ(ComputeSpriteBlendMode(kOpShadow, kAlphaSrc, kAlphaInvSrc, 1.f), 3);
	EXPECT_EQ(ComputeSpriteBlendMode(kOpAdd, kAlphaSrc, kAlphaOne, 1.f), 2);
	EXPECT_EQ(ComputeSpriteBlendMode(kOpAdd, kAlphaSrc, kAlphaInvSrc, 0.5f), 1);
	EXPECT_EQ(ComputeSpriteBlendMode(kOpAdd, kAlphaSrc, kAlphaInvSrc, 1.f), 0);
	// [rc4l] The subtract styles subtract whatever their alpha, as GL's blend equation does.
	EXPECT_EQ(ComputeSpriteBlendMode(kOpSub, kAlphaSrc, kAlphaInvSrc, 1.f), kBlendSubtract);
	EXPECT_EQ(ComputeSpriteBlendMode(kOpRevSub, kAlphaSrc, kAlphaOne, 0.5f), kBlendRevSubtract);
	// [rc4l] Shadow wins over an additive destination, and a decal fading out over its life is translucent.
	EXPECT_EQ(ComputeSpriteBlendMode(kOpShadow, kAlphaSrc, kAlphaOne, 0.5f), 3);
	EXPECT_EQ(ComputeSpriteBlendMode(kOpAdd, kAlphaSrc, kAlphaInvSrc, 0.4f), 1);
	// [rc4l] One 8-bit step: 255/255 is opaque and 254/255 is not.
	EXPECT_EQ(ComputeSpriteBlendMode(kOpAdd, kAlphaSrc, kAlphaInvSrc, 255.f / 255.f), 0);
	EXPECT_EQ(ComputeSpriteBlendMode(kOpAdd, kAlphaSrc, kAlphaInvSrc, 254.f / 255.f), 1);
}

// [Doruk-Aksoy] UZDoom's colour styles keep their own blend at full alpha, where drawing them opaque would hide the screen they multiply or tint.
TEST(SpriteStyle, ColourStylesTakeTheirOwnBlendAtAnyAlpha)
{
	for (float trans : { 1.f, 0.5f })
	{
		EXPECT_EQ(kBlendMultiply, ComputeSpriteBlendMode(kOpAdd, kAlphaDstCol, kAlphaZero, trans));
		EXPECT_EQ(kBlendInvMultiply, ComputeSpriteBlendMode(kOpAdd, kAlphaInvDstCol, kAlphaZero, trans));
		EXPECT_EQ(kBlendColorBlend, ComputeSpriteBlendMode(kOpAdd, kAlphaSrcCol, kAlphaInvSrcCol, trans));
		EXPECT_EQ(kBlendColorAdd, ComputeSpriteBlendMode(kOpAdd, kAlphaSrcCol, kAlphaOne, trans));
	}
	// [Doruk-Aksoy] Source at full alpha is STYLE_Normal's equivalent and draws solid; below it, GL's (one, zero) overwrites the screen.
	EXPECT_EQ(kBlendOpaque, ComputeSpriteBlendMode(kOpAdd, kAlphaOne, kAlphaZero, 1.f));
	EXPECT_EQ(kBlendSource, ComputeSpriteBlendMode(kOpAdd, kAlphaOne, kAlphaZero, 0.5f));
	// [Doruk-Aksoy] A colour factor paired with anything else, or under another op, is no colour style.
	EXPECT_EQ(kBlendTranslucent, ComputeSpriteBlendMode(kOpAdd, kAlphaSrcCol, kAlphaZero, 0.5f));
	EXPECT_EQ(kBlendOpaque, ComputeSpriteBlendMode(kOpAdd, kAlphaSrc, kAlphaInvSrcCol, 1.f));
	EXPECT_EQ(kBlendOpaque, ComputeSpriteBlendMode(kOpAdd, kAlphaDstCol, kAlphaInvSrc, 1.f));
	EXPECT_EQ(kBlendSubtract, ComputeSpriteBlendMode(kOpSub, kAlphaDstCol, kAlphaZero, 1.f));
	EXPECT_EQ(kBlendOpaque, ComputeSpriteBlendMode(kOpNone, kAlphaDstCol, kAlphaZero, 1.f));
}

// [rc4l] A fuzzy decal keeps the raw fuzz op, and GL draws it and every op past it with the DST_COLOR fallback.
TEST(SpriteStyle, EveryFuzzOpTakesTheFuzzBlend)
{
	EXPECT_EQ(kBlendFuzz, ComputeSpriteBlendMode(kOpFuzz, kAlphaSrc, kAlphaInvSrc, 1.f));
	EXPECT_EQ(kBlendFuzz, ComputeSpriteBlendMode(kOpFuzz + 3, kAlphaSrc, kAlphaInvSrc, 0.5f));
	EXPECT_EQ(kBlendRevSubtract, ComputeSpriteBlendMode(kOpRevSub, kAlphaSrc, kAlphaOne, 1.f));
}

// [rc4l] An actor in STYLE_Normal draws its model whole; any other culls, clockwise front faces in the world and counter-clockwise on the HUD.
TEST(SpriteStyle, AModelIsCulledUnlessItsActorIsNormal)
{
	EXPECT_EQ(kCullNone, ComputeModelCull(true, false, 0));
	EXPECT_EQ(kCullNone, ComputeModelCull(true, true, 0));
	EXPECT_EQ(kCullFrontClockwise, ComputeModelCull(false, false, 0));
	EXPECT_EQ(kCullFrontCounterClockwise, ComputeModelCull(false, true, 0));
}

// [Doruk-Aksoy] MODELDEF's DONTCULLBACKFACES draws a blended world model whole, while a HUD model still culls as UZDoom's does.
TEST(SpriteStyle, DontCullBackfacesKeepsABlendedWorldModelWhole)
{
	EXPECT_EQ(kCullNone, ComputeModelCull(false, false, kModelDontCull));
	EXPECT_EQ(kCullNone, ComputeModelCull(true, false, kModelDontCull));
	EXPECT_EQ(kCullNone, ComputeModelCull(true, true, kModelDontCull));
	EXPECT_EQ(kCullFrontCounterClockwise, ComputeModelCull(false, true, kModelDontCull));
}

// [Doruk-Aksoy] MODELDEF's FORCECULLBACKFACES culls a model in STYLE_Normal too, in the world and on the HUD, and wins over DONTCULLBACKFACES.
TEST(SpriteStyle, ForceCullBackfacesCullsEvenANormalModel)
{
	EXPECT_EQ(kCullFrontClockwise, ComputeModelCull(true, false, kModelForceCull));
	EXPECT_EQ(kCullFrontCounterClockwise, ComputeModelCull(true, true, kModelForceCull));
	EXPECT_EQ(kCullFrontClockwise, ComputeModelCull(false, false, kModelForceCull));
	EXPECT_EQ(kCullFrontClockwise, ComputeModelCull(true, false, kModelForceCull | kModelDontCull));
	EXPECT_EQ(kCullFrontClockwise, ComputeModelCull(false, false, kModelForceCull | kModelDontCull));
	EXPECT_EQ(kCullFrontCounterClockwise, ComputeModelCull(true, true, kModelForceCull | kModelDontCull));
}

// [rc4l] A shadow is grey at 0.44 alpha, fogged to black and thinned by coloured fog; additive and fade-to-black styles fog to black; the rest keep their alpha and fog.
TEST(SpriteStyle, DrawLookIsGLSpritesTranslucentSetup)
{
	const SpriteStyle shadow = { kOpShadow, kAlphaSrc, kAlphaInvSrc, 0 };
	SpriteDrawLook l = ComputeSpriteDrawLook(shadow, 1.f, true, 0, 300.f, false);
	EXPECT_TRUE(l.shadow);
	EXPECT_TRUE(l.additiveFog);
	EXPECT_FLOAT_EQ(0.44f, l.alpha);
	l = ComputeSpriteDrawLook(shadow, 1.f, false, 95, 350.f, false);
	EXPECT_NEAR(0.44f * (0.05f + 0.587f), l.alpha, 1e-3f);
	l = ComputeSpriteDrawLook(shadow, 1.f, false, 255, 1e6f, false);
	EXPECT_NEAR(0.44f * 0.05f, l.alpha, 1e-6f);

	const SpriteStyle add = { kOpAdd, kAlphaSrc, kAlphaOne, 0 };
	l = ComputeSpriteDrawLook(add, 0.7f, false, 95, 350.f, false);
	EXPECT_FALSE(l.shadow);
	EXPECT_TRUE(l.additiveFog);
	EXPECT_FLOAT_EQ(0.7f, l.alpha);

	const SpriteStyle faded = { kOpAdd, kAlphaSrc, kAlphaInvSrc, kFlagFadeToBlack };
	EXPECT_TRUE(ComputeSpriteDrawLook(faded, 1.f, true, 0, 0.f, false).additiveFog);
	const SpriteStyle translucent = { kOpAdd, kAlphaSrc, kAlphaInvSrc, 0 };
	l = ComputeSpriteDrawLook(translucent, 0.5f, false, 95, 350.f, false);
	EXPECT_FALSE(l.additiveFog);
	EXPECT_FALSE(l.shadow);
	EXPECT_FALSE(l.fogLayer);
	EXPECT_FLOAT_EQ(0.5f, l.alpha);
}

// [rc4l] A subtract sprite in coloured fog takes GL's fog layer; in black fog, as a model or in another style it does not.
// [rc4l] GL sets a subtract model's blend before turning its op to fuzz, so a fuzz op stands for the actor's own.
TEST(SpriteStyle, AModelDrawsWithItsActorsOpWhereDrawSaysFuzz)
{
	EXPECT_EQ(5, ComputeModelBlendOp(9, 5, 9));
	EXPECT_EQ(2, ComputeModelBlendOp(2, 5, 9));
}

TEST(SpriteStyle, APlainLookIsItsAlphaAlone)
{
	const SpriteDrawLook look = ComputePlainDrawLook(0.25f);
	EXPECT_FALSE(look.additiveFog);
	EXPECT_FALSE(look.shadow);
	EXPECT_FALSE(look.fogLayer);
	EXPECT_FLOAT_EQ(0.25f, look.alpha);
}

TEST(SpriteStyle, OnlyASubtractSpriteInColouredFogTakesTheFogLayer)
{
	const SpriteStyle sub = { kOpRevSub, kAlphaSrc, kAlphaOne, 0 };
	const SpriteStyle subFromScreen = { kOpSub, kAlphaSrc, kAlphaOne, 0 };
	EXPECT_TRUE(ComputeSpriteDrawLook(sub, 1.f, false, 95, 300.f, false).fogLayer);
	EXPECT_TRUE(ComputeSpriteDrawLook(subFromScreen, 1.f, false, 95, 300.f, false).fogLayer);
	EXPECT_FALSE(ComputeSpriteDrawLook(sub, 1.f, true, 0, 300.f, false).fogLayer);
	EXPECT_FALSE(ComputeSpriteDrawLook(sub, 1.f, false, 95, 300.f, true).fogLayer);
	const SpriteStyle add = { kOpAdd, kAlphaSrc, kAlphaOne, 0 };
	EXPECT_FALSE(ComputeSpriteDrawLook(add, 1.f, false, 95, 300.f, false).fogLayer);
}

TEST(SpriteStyle, TheWeaponTakesTheFuzzAndAlphaRulesWithoutBeingMadeSolid)
{
	const SpriteStyle normal = { kOpAdd, kAlphaSrc, kAlphaInvSrc, 0 };
	const SpriteStyle translucent = { kOpAdd, kAlphaSrc, kAlphaInvSrc, 0 };
	WeaponStyleOut w = ComputeWeaponStyle(normal, false, 0.75f, 0.5f, 0, translucent);
	EXPECT_FLOAT_EQ(0.75f, w.trans);
	EXPECT_EQ(kAlphaSrc, w.style.srcAlpha);
	EXPECT_FALSE(w.noBright);
	const SpriteStyle fuzz = { kOpFuzz, kAlphaSrc, kAlphaInvSrc, 0 };
	w = ComputeWeaponStyle(fuzz, true, 1.f, 0.5f, 0, translucent);
	EXPECT_EQ(kOpShadow, w.style.blendOp);
	EXPECT_TRUE(w.noBright);
	EXPECT_FALSE(w.fuzzShader);
	EXPECT_FLOAT_EQ(1.f, w.trans);
	w = ComputeWeaponStyle(fuzz, true, 1.f, 0.5f, 2, translucent);
	EXPECT_FLOAT_EQ(0.99f, w.trans);
	EXPECT_TRUE(w.fuzzShader);
	const SpriteStyle souls = { kOpAdd, kAlphaSrc, kAlphaInvSrc, kFlagTransSouls };
	EXPECT_FLOAT_EQ(0.5f, ComputeWeaponStyle(souls, false, 1.f, 0.5f, 0, translucent).trans);
	const SpriteStyle one = { kOpAdd, kAlphaSrc, kAlphaInvSrc, kFlagAlpha1 };
	EXPECT_FLOAT_EQ(1.f, ComputeWeaponStyle(one, false, 0.25f, 0.5f, 0, translucent).trans);
	// [rc4l] A zero transsouls stays zero rather than falling back to the actor's alpha.
	EXPECT_FLOAT_EQ(0.f, ComputeWeaponStyle(souls, false, 1.f, 0.f, 0, translucent).trans);
	// [rc4l] An invisible actor's weapon at alpha 0 stays at 0.
	EXPECT_FLOAT_EQ(0.f, ComputeWeaponStyle(normal, false, 0.f, 0.5f, 0, translucent).trans);
}

// [rc4l] An imp's fireball: additive, opaque and fullbright from a sprite with no translucent texels, which r_usecolorblending blends by its own colour.
TEST(SpriteStyle, AnOpaqueFullbrightAdditiveSpriteBlendsByItsColour)
{
	const SpriteStyle add = { kOpAdd, kAlphaSrc, kAlphaOne, 0 };
	const ColorBlendIn in = { true, false, true, true, false };
	EXPECT_TRUE(ComputeColorBlending(add, 1.f, in));
	// [rc4l] Not when anything GL checks says otherwise: translucent, off, a fixed colormap, a model, not fullbright, a translucent texture.
	EXPECT_FALSE(ComputeColorBlending(add, 0.75f, in));
	ColorBlendIn off = in; off.enabled = false;
	EXPECT_FALSE(ComputeColorBlending(add, 1.f, off));
	ColorBlendIn fixed = in; fixed.fixedColormap = true;
	EXPECT_FALSE(ComputeColorBlending(add, 1.f, fixed));
	ColorBlendIn model = in; model.sprite = false;
	EXPECT_FALSE(ComputeColorBlending(add, 1.f, model));
	ColorBlendIn dim = in; dim.fullbright = false;
	EXPECT_FALSE(ComputeColorBlending(add, 1.f, dim));
	ColorBlendIn soft = in; soft.textureTransparent = true;
	EXPECT_FALSE(ComputeColorBlending(add, 1.f, soft));
	// [rc4l] Nor for a style that is not source alpha added onto one.
	EXPECT_FALSE(ComputeColorBlending(kTranslucent, 1.f, in));
	EXPECT_FALSE(ComputeColorBlending({ kOpSub, kAlphaSrc, kAlphaOne, 0 }, 1.f, in));
	EXPECT_FALSE(ComputeColorBlending({ kOpAdd, kAlphaOne, kAlphaOne, 0 }, 1.f, in));
}
