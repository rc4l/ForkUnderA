// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>

#include <set>
#include <string>

#include "features/hwrender/computation/worldpipelines_compute.h"

using namespace zx::hwrender;

// [rc4l] Only the level's surfaces take the cull mode, only decals are biased, only blended pipelines skip depth writes, and every one has its own name.
TEST(WorldPipelines, EachPipelineIsBuiltForWhatItDraws)
{
	std::set<std::string> names;
	for (int p = 0; p < kWorldPipelines; p++)
	{
		const WorldPipelineDesc d = ComputeWorldPipelineDesc(p);
		names.insert(d.name);
		EXPECT_EQ(p <= kWpAdd || p == kWpMaskedGBuffer || p == kWpTransSolid, d.level) << d.name;
		EXPECT_EQ((p >= kWpMaskedDecal && p <= kWpAddRedAlpha) || p == kWpFuzzDecal, d.depthBias) << d.name;
		EXPECT_EQ(p == kWpFuzzNoCull || p == kWpFuzzDecal || p == kWpFuzzHud, d.blend == kWpBlendFuzz) << d.name;
		EXPECT_EQ((p >= kWpTransHud && p <= kWpSubHud) || p >= kWpMultiplyHud, d.depthWrite) << d.name;
		EXPECT_EQ(p == kWpRevSubNoCull || p == kWpSubNoCull || p == kWpRevSubHud || p == kWpSubHud,
			d.blend == kWpBlendRevSub || d.blend == kWpBlendSub) << d.name;
		EXPECT_EQ(p >= kWpMultiplyNoCull && p != kWpTransSolid, d.blend >= kWpBlendMultiply) << d.name;
	}
	EXPECT_EQ((size_t)kWorldPipelines, names.size());
	EXPECT_EQ(kWpStageOpaque, ComputeWorldPipelineDesc(kWpOpaque).stage);
	EXPECT_EQ(kWpBlendAdd, ComputeWorldPipelineDesc(kWpAddNoCull).blend);
	EXPECT_EQ(kWpBlendAlpha, ComputeWorldPipelineDesc(kWpTransRedAlpha).blend);
	EXPECT_EQ(kWpStageRedAlpha, ComputeWorldPipelineDesc(kWpAddRedAlpha).stage);
	EXPECT_EQ(kWpStageGBuffer, ComputeWorldPipelineDesc(kWpMaskedGBuffer).stage);
	EXPECT_EQ(kWpBlendNone, ComputeWorldPipelineDesc(kWpMaskedDecal).blend);
	// [rc4l] Out of range reads as the opaque one rather than past the table.
	EXPECT_STREQ(ComputeWorldPipelineDesc(kWpOpaque).name, ComputeWorldPipelineDesc(-1).name);
	EXPECT_STREQ(ComputeWorldPipelineDesc(kWpOpaque).name, ComputeWorldPipelineDesc(kWorldPipelines).name);
}

// [Doruk-Aksoy] A second layer vanishing on a reflective floor, which writes its depth: the level's translucent surfaces pass at an equal depth, and nothing else does.
TEST(WorldPipelines, OnlyTheLevelsTranslucentSurfacesDrawAtAnEqualDepth)
{
	for (int p = -1; p <= kWorldPipelines; p++)
		EXPECT_EQ(p == kWpTrans || p == kWpAdd || p == kWpTransSolid, ComputeWorldPipelineDrawsAtEqual(p)) << p;
}

// [Doruk-Aksoy] A sprite's foot showing through a reflective floor: its translucent surface hides what is behind it, one that adds, an opaque one and one that reflects nothing do not.
TEST(WorldPipelines, AReflectivePlanesTranslucentSurfaceIsPaintedSolid)
{
	EXPECT_TRUE(ComputePaintsSolid(true, 1));
	EXPECT_FALSE(ComputePaintsSolid(true, 0));
	EXPECT_FALSE(ComputePaintsSolid(true, 2));
	EXPECT_FALSE(ComputePaintsSolid(false, 1));
	const WorldPipelineDesc plain = ComputeWorldPipelineDesc(kWpTrans), solid = ComputeWorldPipelineDesc(kWpTransSolid);
	EXPECT_EQ(plain.stage, solid.stage);
	EXPECT_EQ(plain.blend, solid.blend);
	EXPECT_FALSE(plain.depthWrite);
	EXPECT_TRUE(solid.depthWrite);
}

// [Doruk-Aksoy] Every pipeline but the red-alpha decals' runs a hardware shader's own program, and nothing outside the table does.
TEST(WorldPipelines, AllButRedAlphaTakeAUserShader)
{
	for (int p = 0; p < kWorldPipelines; p++)
		EXPECT_EQ(p != kWpTransRedAlpha && p != kWpAddRedAlpha, ComputeWorldPipelineTakesUserShader(p)) << p;
	EXPECT_FALSE(ComputeWorldPipelineTakesUserShader(-1));
	EXPECT_FALSE(ComputeWorldPipelineTakesUserShader(kWorldPipelines));
}

// [Doruk-Aksoy] Only the sprite and model pipelines are made ahead for every GLDEFS shader, each one taking user shaders.
TEST(WorldPipelines, OnlyDynamicSpritePipelinesArePrewarmed)
{
	int prewarmed = 0;
	for (int p = -1; p <= kWorldPipelines; p++)
	{
		if (!ComputeDynamicUserPrewarm(p)) continue;
		prewarmed++;
		EXPECT_TRUE(ComputeWorldPipelineTakesUserShader(p)) << p;
		EXPECT_FALSE(ComputeWorldPipelineDesc(p).level) << p;
	}
	EXPECT_EQ(3, prewarmed);
	EXPECT_TRUE(ComputeDynamicUserPrewarm(ComputeDynamicPipeline(0, false, false, false)));
	EXPECT_TRUE(ComputeDynamicUserPrewarm(ComputeDynamicPipeline(2, false, false, false)));
	EXPECT_TRUE(ComputeDynamicUserPrewarm(kWpMaskedNoCull));
	EXPECT_FALSE(ComputeDynamicUserPrewarm(ComputeDynamicPipeline(0, false, false, true)));
	EXPECT_FALSE(ComputeDynamicUserPrewarm(kWpMasked));
}

// [Doruk-Aksoy] Only the alpha-blended and additive 2D twins are made ahead, in the scene's format only while the scene is 16-bit.
TEST(WorldPipelines, Only2DAlphaAndAdditiveTwinsArePrewarmed)
{
	EXPECT_TRUE(ComputeUser2DPrewarm(0, 0, false));
	EXPECT_FALSE(ComputeUser2DPrewarm(0, 1, false));
	EXPECT_TRUE(ComputeUser2DPrewarm(0, 1, true));
	EXPECT_TRUE(ComputeUser2DPrewarm(1, 0, false));
	EXPECT_FALSE(ComputeUser2DPrewarm(2, 0, true));
	EXPECT_FALSE(ComputeUser2DPrewarm(3, 0, true));
	EXPECT_FALSE(ComputeUser2DPrewarm(0, 2, true));
}

TEST(WorldPipelines, ABatchIsMaskedAdditiveOrTranslucent)
{
	EXPECT_EQ(kWpMasked, ComputeBatchPipeline(0));
	EXPECT_EQ(kWpAdd, ComputeBatchPipeline(2));
	EXPECT_EQ(kWpTrans, ComputeBatchPipeline(1));
	EXPECT_EQ(kWpTrans, ComputeBatchPipeline(3));
}

// [rc4l] A red-alpha mask wins over a decal's bias, which wins over a sprite's, each additive or not.
// [Doruk-Aksoy] Only a plain additive sprite moves onto the premultiplied translucent pipeline, and only while fua_dg_premulblend is on.
TEST(WorldPipelines, PremultipliedBlendMergesOnlyPlainAdditiveSprites)
{
	EXPECT_EQ(kWpTransNoCull, ComputePremulPipeline(kWpAddNoCull, true, -1));
	EXPECT_EQ(kWpAddNoCull, ComputePremulPipeline(kWpAddNoCull, false, -1)) << "off";
	EXPECT_EQ(kWpAddNoCull, ComputePremulPipeline(kWpAddNoCull, true, 0)) << "a GLDEFS shader's program keeps its own blend";
	EXPECT_EQ(kWpTransNoCull, ComputePremulPipeline(kWpTransNoCull, true, -1));
	EXPECT_EQ(kWpAddDecal, ComputePremulPipeline(kWpAddDecal, true, -1));
	EXPECT_EQ(kWpAddHud, ComputePremulPipeline(kWpAddHud, true, -1));
}

TEST(WorldPipelines, ADynamicDrawTakesItsMaskDecalOrSpritePipeline)
{
	EXPECT_EQ(kWpAddRedAlpha, ComputeDynamicPipeline(2, true, true, false));
	EXPECT_EQ(kWpTransRedAlpha, ComputeDynamicPipeline(1, true, false, false));
	EXPECT_EQ(kWpAddDecal, ComputeDynamicPipeline(2, false, true, false));
	EXPECT_EQ(kWpTransDecal, ComputeDynamicPipeline(0, false, true, false));
	EXPECT_EQ(kWpAddNoCull, ComputeDynamicPipeline(2, false, false, false));
	EXPECT_EQ(kWpTransNoCull, ComputeDynamicPipeline(1, false, false, false));
	EXPECT_EQ(kWpTransNoCull, ComputeDynamicPipeline(0, false, false, false));
	// [rc4l] A shadow and a fuzzy decal multiply the screen, the decal biased onto its wall.
	EXPECT_EQ(kWpFuzzNoCull, ComputeDynamicPipeline(3, false, false, false));
	EXPECT_EQ(kWpFuzzDecal, ComputeDynamicPipeline(3, false, true, false));
	// [rc4l] The subtract styles have sprite pipelines of their own, and a decal in one draws translucent.
	EXPECT_EQ(kWpRevSubNoCull, ComputeDynamicPipeline(4, false, false, false));
	EXPECT_EQ(kWpSubNoCull, ComputeDynamicPipeline(5, false, false, false));
	EXPECT_EQ(kWpTransDecal, ComputeDynamicPipeline(4, false, true, false));
	EXPECT_EQ(kWpTransRedAlpha, ComputeDynamicPipeline(5, true, false, false));
	// [Doruk-Aksoy] The colour styles have sprite pipelines of their own, and a decal in one draws translucent.
	EXPECT_EQ(kWpMultiplyNoCull, ComputeDynamicPipeline(6, false, false, false));
	EXPECT_EQ(kWpInvMultiplyNoCull, ComputeDynamicPipeline(7, false, false, false));
	EXPECT_EQ(kWpColorBlendNoCull, ComputeDynamicPipeline(8, false, false, false));
	EXPECT_EQ(kWpSourceNoCull, ComputeDynamicPipeline(9, false, false, false));
	EXPECT_EQ(kWpColorAddNoCull, ComputeDynamicPipeline(10, false, false, false));
	EXPECT_EQ(kWpTransDecal, ComputeDynamicPipeline(6, false, true, false));
	// [rc4l] An unknown mode draws translucent rather than reading past the table.
	EXPECT_EQ(kWpTransNoCull, ComputeDynamicPipeline(11, false, false, false));
}

// [rc4l] The world pipelines and the projected decals draw a style with one equation, the one GL's gl_GetRenderStyle sets.
TEST(WorldPipelines, EachBlendIsGLsEquation)
{
	const struct { int blend, src, dst, op; } want[] = {
		{ kWpBlendAlpha, kBlendFactorSrcAlpha, kBlendFactorInvSrcAlpha, kBlendOpAdd },
		{ kWpBlendAdd, kBlendFactorSrcAlpha, kBlendFactorOne, kBlendOpAdd },
		{ kWpBlendRevSub, kBlendFactorSrcAlpha, kBlendFactorOne, kBlendOpRevSubtract },
		{ kWpBlendSub, kBlendFactorSrcAlpha, kBlendFactorOne, kBlendOpSubtract },
		{ kWpBlendFuzz, kBlendFactorDestColor, kBlendFactorInvSrcAlpha, kBlendOpAdd },
		{ kWpBlendPremul, kBlendFactorOne, kBlendFactorInvSrcAlpha, kBlendOpAdd },
		// [Doruk-Aksoy] UZDoom's colour styles' factors, each blended by addition.
		{ kWpBlendMultiply, kBlendFactorDestColor, kBlendFactorZero, kBlendOpAdd },
		{ kWpBlendInvMultiply, kBlendFactorInvDestColor, kBlendFactorZero, kBlendOpAdd },
		{ kWpBlendColorBlend, kBlendFactorSrcColor, kBlendFactorInvSrcColor, kBlendOpAdd },
		{ kWpBlendSource, kBlendFactorOne, kBlendFactorZero, kBlendOpAdd },
		{ kWpBlendColorAdd, kBlendFactorSrcColor, kBlendFactorOne, kBlendOpAdd },
		// [Doruk-Aksoy] Outside the table reads as none's rather than past it.
		{ -1, kBlendFactorSrcAlpha, kBlendFactorOne, kBlendOpAdd },
		{ kWpBlends, kBlendFactorSrcAlpha, kBlendFactorOne, kBlendOpAdd },
	};
	for (const auto &w : want)
	{
		const BlendEquation e = ComputeBlendEquation(w.blend);
		EXPECT_EQ(w.src, e.src) << w.blend;
		EXPECT_EQ(w.dst, e.dst) << w.blend;
		EXPECT_EQ(w.op, e.op) << w.blend;
	}
	EXPECT_EQ(kWpBlendFuzz, ComputeDecalPassBlend(true, false));
	EXPECT_EQ(kWpBlendAdd, ComputeDecalPassBlend(false, true));
	EXPECT_EQ(kWpBlendAlpha, ComputeDecalPassBlend(false, false));
}

// [rc4l] A blended HUD model writes depth in every blend, as GL's HUD step leaves glDepthMask on.
TEST(WorldPipelines, AHudModelTakesItsDepthWritingBlend)
{
	EXPECT_EQ(kWpTransHud, ComputeDynamicPipeline(1, false, false, true));
	EXPECT_EQ(kWpAddHud, ComputeDynamicPipeline(2, false, false, true));
	EXPECT_EQ(kWpFuzzHud, ComputeDynamicPipeline(3, false, false, true));
	EXPECT_EQ(kWpRevSubHud, ComputeDynamicPipeline(4, false, false, true));
	EXPECT_EQ(kWpSubHud, ComputeDynamicPipeline(5, false, false, true));
	EXPECT_EQ(kWpMultiplyHud, ComputeDynamicPipeline(6, false, false, true));
	EXPECT_EQ(kWpInvMultiplyHud, ComputeDynamicPipeline(7, false, false, true));
	EXPECT_EQ(kWpColorBlendHud, ComputeDynamicPipeline(8, false, false, true));
	EXPECT_EQ(kWpSourceHud, ComputeDynamicPipeline(9, false, false, true));
	EXPECT_EQ(kWpColorAddHud, ComputeDynamicPipeline(10, false, false, true));
	EXPECT_EQ(kWpTransHud, ComputeDynamicPipeline(-1, false, false, true));
}

// [Doruk-Aksoy] A pipeline takes the binding of the first earlier one it is compatible with, and the first of each layout makes its own.
TEST(WorldPipelines, APipelineSharesTheFirstCompatibleBinding)
{
	const int layout[] = { 0, 1, 0, 0, 1, 2 };
	int shared[6];
	for (int i = 0; i < 6; i++) shared[i] = ComputeSharedWorldBinding(i, [&](int earlier) { return layout[earlier] == layout[i]; });
	EXPECT_EQ(-1, shared[0]);
	EXPECT_EQ(-1, shared[1]);
	EXPECT_EQ(0, shared[2]);
	EXPECT_EQ(0, shared[3]);
	EXPECT_EQ(1, shared[4]);
	EXPECT_EQ(-1, shared[5]);
}
