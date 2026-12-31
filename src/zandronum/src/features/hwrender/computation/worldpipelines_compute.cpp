// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/hwrender/computation/worldpipelines_compute.h"

namespace zx { namespace hwrender {

WorldPipelineDesc ComputeWorldPipelineDesc(int pipeline)
{
	static const WorldPipelineDesc kDescs[kWorldPipelines] = {
		{ "fua scene PSO opaque",               kWpStageOpaque,   kWpBlendNone,  true,  false },
		{ "fua scene PSO masked",               kWpStageMasked,   kWpBlendNone,  true,  false },
		{ "fua scene PSO translucent",          kWpStageTrans,    kWpBlendAlpha, true,  false },
		{ "fua scene PSO additive",             kWpStageTrans,    kWpBlendAdd,   true,  false },
		{ "fua sprite PSO masked",              kWpStageMasked,   kWpBlendNone,  false, false },
		{ "fua sprite PSO translucent",         kWpStageTrans,    kWpBlendAlpha, false, false },
		{ "fua sprite PSO additive",            kWpStageTrans,    kWpBlendAdd,   false, false },
		{ "fua decal PSO masked",               kWpStageMasked,   kWpBlendNone,  false, true  },
		{ "fua decal PSO translucent",          kWpStageTrans,    kWpBlendAlpha, false, true  },
		{ "fua decal PSO additive",             kWpStageTrans,    kWpBlendAdd,   false, true  },
		{ "fua decal PSO redalpha translucent", kWpStageRedAlpha, kWpBlendAlpha, false, true  },
		{ "fua decal PSO redalpha additive",    kWpStageRedAlpha, kWpBlendAdd,   false, true  },
		{ "fua scene PSO masked + gbuffer",     kWpStageGBuffer,  kWpBlendNone,  true,  false },
		{ "fua sprite PSO reverse subtract",    kWpStageTrans,    kWpBlendRevSub, false, false },
		{ "fua sprite PSO subtract",            kWpStageTrans,    kWpBlendSub,   false, false },
		{ "fua sprite PSO fuzz",                kWpStageTrans,    kWpBlendFuzz,  false, false },
		{ "fua decal PSO fuzz",                 kWpStageTrans,    kWpBlendFuzz,  false, true  },
		{ "fua HUD model PSO translucent",      kWpStageTrans,    kWpBlendAlpha, false, false, true },
		{ "fua HUD model PSO additive",         kWpStageTrans,    kWpBlendAdd,   false, false, true },
		{ "fua HUD model PSO fuzz",             kWpStageTrans,    kWpBlendFuzz,  false, false, true },
		{ "fua HUD model PSO reverse subtract", kWpStageTrans,    kWpBlendRevSub, false, false, true },
		{ "fua HUD model PSO subtract",         kWpStageTrans,    kWpBlendSub,   false, false, true },
		{ "fua sprite PSO multiply",            kWpStageTrans,    kWpBlendMultiply,    false, false },
		{ "fua sprite PSO inverse multiply",    kWpStageTrans,    kWpBlendInvMultiply, false, false },
		{ "fua sprite PSO colour blend",        kWpStageTrans,    kWpBlendColorBlend,  false, false },
		{ "fua sprite PSO source",              kWpStageTrans,    kWpBlendSource,      false, false },
		{ "fua sprite PSO colour add",          kWpStageTrans,    kWpBlendColorAdd,    false, false },
		{ "fua HUD model PSO multiply",         kWpStageTrans,    kWpBlendMultiply,    false, false, true },
		{ "fua HUD model PSO inverse multiply", kWpStageTrans,    kWpBlendInvMultiply, false, false, true },
		{ "fua HUD model PSO colour blend",     kWpStageTrans,    kWpBlendColorBlend,  false, false, true },
		{ "fua HUD model PSO source",           kWpStageTrans,    kWpBlendSource,      false, false, true },
		{ "fua HUD model PSO colour add",       kWpStageTrans,    kWpBlendColorAdd,    false, false, true },
		{ "fua scene PSO translucent solid",    kWpStageTrans,    kWpBlendAlpha,       true,  false, true },
	};
	return kDescs[(pipeline >= 0 && pipeline < kWorldPipelines) ? pipeline : kWpOpaque];
}

bool ComputeWorldPipelineDrawsAtEqual(int pipeline)
{
	const WorldPipelineDesc d = ComputeWorldPipelineDesc(pipeline);
	return d.level && d.blend != kWpBlendNone;
}

bool ComputePaintsSolid(bool reflective, int blendMode)
{
	return reflective && blendMode != 0 && ComputeBatchPipeline(blendMode) == kWpTrans;
}

bool ComputeWorldPipelineTakesUserShader(int pipeline)
{
	return pipeline >= 0 && pipeline < kWorldPipelines && ComputeWorldPipelineDesc(pipeline).stage != kWpStageRedAlpha;
}

bool ComputeDynamicUserPrewarm(int pipeline)
{
	return pipeline == kWpMaskedNoCull || pipeline == kWpTransNoCull || pipeline == kWpAddNoCull;
}

bool ComputeUser2DPrewarm(int mode, int slot, bool scene16)
{
	return (mode == 0 || mode == 1) && (slot == 0 || (slot == 1 && scene16));
}

int ComputeBatchPipeline(int blendMode)
{
	if (blendMode == 0) return kWpMasked;
	return (blendMode == 2) ? kWpAdd : kWpTrans;
}

int ComputeDynamicPipeline(int blendMode, bool redAlpha, bool depthBias, bool hud)
{
	const bool add = blendMode == 2;
	if (redAlpha) return add ? kWpAddRedAlpha : kWpTransRedAlpha;
	if (blendMode == 3 && depthBias) return kWpFuzzDecal;
	if (depthBias) return add ? kWpAddDecal : kWpTransDecal;
	// [rc4l] Sprites and models by blend mode 0 to 10, in the world and on the HUD.
	static const int kByBlend[][2] = {
		{ kWpTransNoCull, kWpTransHud }, { kWpTransNoCull, kWpTransHud }, { kWpAddNoCull, kWpAddHud },
		{ kWpFuzzNoCull, kWpFuzzHud }, { kWpRevSubNoCull, kWpRevSubHud }, { kWpSubNoCull, kWpSubHud },
		{ kWpMultiplyNoCull, kWpMultiplyHud }, { kWpInvMultiplyNoCull, kWpInvMultiplyHud }, { kWpColorBlendNoCull, kWpColorBlendHud },
		{ kWpSourceNoCull, kWpSourceHud }, { kWpColorAddNoCull, kWpColorAddHud },
	};
	const int modes = (int)(sizeof(kByBlend) / sizeof(kByBlend[0]));
	return kByBlend[(blendMode >= 0 && blendMode < modes) ? blendMode : 1][hud ? 1 : 0];
}

int ComputePremulPipeline(int pipeline, bool premul, int userShader)
{
	return premul && userShader < 0 && pipeline == kWpAddNoCull ? kWpTransNoCull : pipeline;
}

BlendEquation ComputeBlendEquation(int blend)
{
	// [Doruk-Aksoy] Indexed by kWpBlend*, the colour styles' factors as UZDoom's ApplyBlendMode maps them.
	static const BlendEquation kEquations[kWpBlends] = {
		{ kBlendFactorSrcAlpha, kBlendFactorOne, kBlendOpAdd },               // [rc4l] none, never blended
		{ kBlendFactorSrcAlpha, kBlendFactorInvSrcAlpha, kBlendOpAdd },
		{ kBlendFactorSrcAlpha, kBlendFactorOne, kBlendOpAdd },
		{ kBlendFactorSrcAlpha, kBlendFactorOne, kBlendOpRevSubtract },
		{ kBlendFactorSrcAlpha, kBlendFactorOne, kBlendOpSubtract },
		{ kBlendFactorDestColor, kBlendFactorInvSrcAlpha, kBlendOpAdd },
		{ kBlendFactorOne, kBlendFactorInvSrcAlpha, kBlendOpAdd },
		{ kBlendFactorDestColor, kBlendFactorZero, kBlendOpAdd },
		{ kBlendFactorInvDestColor, kBlendFactorZero, kBlendOpAdd },
		{ kBlendFactorSrcColor, kBlendFactorInvSrcColor, kBlendOpAdd },
		{ kBlendFactorOne, kBlendFactorZero, kBlendOpAdd },
		{ kBlendFactorSrcColor, kBlendFactorOne, kBlendOpAdd },
	};
	return kEquations[(blend >= 0 && blend < kWpBlends) ? blend : kWpBlendNone];
}

int ComputeDecalPassBlend(bool fuzzPass, bool additivePass)
{
	return fuzzPass ? kWpBlendFuzz : additivePass ? kWpBlendAdd : kWpBlendAlpha;
}

}} // namespace zx::hwrender
