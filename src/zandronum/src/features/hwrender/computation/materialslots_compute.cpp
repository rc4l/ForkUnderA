// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/hwrender/computation/materialslots_compute.h"

#include <initializer_list>
#include <string.h>

namespace zx { namespace hwrender {

unsigned ComputeLayerRowWord(int slot)
{
	return kMaxMaterialSlots + (unsigned)slot * kLayerRowWords;
}

unsigned ComputeSlotRemapWords()
{
	return ComputeLayerRowWord(kMaxMaterialSlots + kActorLayerRows);
}

int ComputeActorLayerRow(int actorMaterial)
{
	return kMaxMaterialSlots + actorMaterial;
}

std::string ComputeActorLayerRowDefine(int actorMaterial, int shift)
{
	if (actorMaterial < 0 || actorMaterial >= kActorLayerRows) return "";
	const std::string row = "#define FUA_ACTOR_LAYER_ROW " + std::to_string(ComputeLayerRowWord(ComputeActorLayerRow(actorMaterial)) + kLayerRowCustom / 2) + "u\n";
	return shift > 0 ? row + "#define FUA_ACTOR_LAYER_SHIFT " + std::to_string(shift) + "\n" : row;
}

void ComputeOverlayActorLayers(const void *(&layers)[kLayerRowEntries], const void *const *actor, int count, int offset)
{
	for (int k = kLayerRowCustom; k < kLayerRowEntries; k++)
	{
		const int i = k - kLayerRowCustom;
		if (i < offset) continue;
		layers[k] = i - offset < count ? actor[i - offset] : nullptr;
	}
}

void ComputeLayerRow(const int (&slots)[kLayerRowEntries], unsigned spare, unsigned (&row)[kLayerRowWords])
{
	for (int w = 0; w < kLayerRowWords; w++)
	{
		unsigned half[2];
		for (int h = 0; h < 2; h++)
		{
			const int entry = w * 2 + h;
			half[h] = (entry == kLayerSpareEntry ? spare : (unsigned)(slots[entry] > 0 ? slots[entry] : 0)) & 0xffffu;
		}
		row[w] = half[0] | (half[1] << 16);
	}
}

void ComputeLayerPresenceRow(const bool (&present)[kLayerRowEntries], unsigned spare, unsigned (&row)[kLayerRowWords])
{
	int slots[kLayerRowEntries];
	for (int k = 0; k < kLayerRowEntries; k++) slots[k] = present[k] ? 1 : 0;
	ComputeLayerRow(slots, spare, row);
}

std::string ComputeLayerBindingName(int layer)
{
	return "uLayer" + std::to_string(layer);
}

// [Doruk-Aksoy] Every layer reads through uTex's sampler, the same one the pipeline gives them all, since Direct3D's sixteen sampler slots cannot hold one each.
static std::string LayerSampler(int layer)
{
	return "sampler2D(" + ComputeLayerBindingName(layer) + ", uTex_sampler)";
}

// [Doruk-Aksoy] A GLSL function switching on `layer`, each bound layer's case returning `call` on its sampler and `args`, `fallback` past them.
static std::string LayerSwitch(const std::string &head, const std::string &call, const std::string &args, const std::string &fallback)
{
	std::string s = head + " {\n    switch (layer) {\n";
	for (int l = 0; l < kLayerRowEntries; l++)
		if (l != kLayerSpareEntry) s += "    case " + std::to_string(l) + ": return " + call + "(" + LayerSampler(l) + args + ");\n";
	return s + "    }\n    return " + fallback + ";\n}\n";
}

std::string ComputeLayerBindingsGlsl(int firstBinding)
{
	std::string s = "layout(std140, binding = " + std::to_string(firstBinding) + ") uniform " + kLayerRowBlock + " { uvec4 uLayerRow0; uvec4 uLayerRow1; };\n";
	std::string keep = "vec4 fuaLayerKeep(vec2 uv) {\n    vec4 k = vec4(uLayerRow0 + uLayerRow1);\n";
	int binding = firstBinding + 1;
	for (int l = 0; l < kLayerRowEntries; l++)
	{
		if (l == kLayerSpareEntry) continue;
		s += "layout(binding = " + std::to_string(binding++) + ") uniform texture2D " + ComputeLayerBindingName(l) + ";\n";
		keep += "    k += texture(" + LayerSampler(l) + ", uv);\n";
	}
	return s + LayerSwitch("vec4 fuaLayerSample(int layer, vec2 uv)", "texture", ", uv", "vec4(0.0)") +
		LayerSwitch("ivec2 fuaLayerSizeOf(int layer, int lod)", "textureSize", ", lod", "ivec2(1)") +
		LayerSwitch("vec4 fuaLayerFetchOf(int layer, ivec2 p, int lod)", "texelFetch", ", p, lod", "vec4(0.0)") + keep + "    return k;\n}\n";
}

unsigned ComputeMaterialSlotCapacity(const DescriptorLimits &limits)
{
	const unsigned counted[] = { limits.perStageSampledImages, limits.perStageSamplers, limits.perStageResources,
		limits.setSampledImages, limits.setSamplers };
	unsigned least = (unsigned)kMaxMaterialSlots + kOtherStageResources;
	for (unsigned c : counted) if (c < least) least = c;
	const unsigned room = least > (unsigned)kOtherStageResources ? least - kOtherStageResources : 0;
	if (room < (unsigned)kMinMaterialSlots) return 0;
	return room < (unsigned)kMaxMaterialSlots ? room : (unsigned)kMaxMaterialSlots;
}

unsigned ComputeCappedSlotCapacity(const DescriptorLimits &limits, int cap)
{
	DescriptorLimits l = limits;
	if (cap > 0)
		for (unsigned *v : { &l.perStageSampledImages, &l.perStageSamplers, &l.perStageResources, &l.setSampledImages, &l.setSamplers })
			if (*v > (unsigned)cap) *v = (unsigned)cap;
	return ComputeMaterialSlotCapacity(l);
}

std::string ComputeShaderWithDefines(const char *source, const std::string &defines)
{
	const char *eol = strchr(source, '\n');
	if (eol == NULL) return source;
	std::string out(source, eol + 1);
	out += defines;
	out += eol + 1;
	return out;
}

std::string ComputeMaterialShaderDefines(unsigned slots, bool array)
{
	std::string d = "#define FUA_MAT_SLOTS " + std::to_string(slots > 0 ? slots : 1u) + "\n";
	if (slots > 0 && array) d += "#define FUA_BINDLESS 1\n";
	return d;
}

int ComputeHeldSlot(int slot, unsigned slots)
{
	return (unsigned)slot < slots ? slot : 0;
}

int ComputeSlotTranslation(int translation, int contentIndex)
{
	return translation == kBrightmapTranslation ? translation : -contentIndex;
}

SlotKind ComputeSlotKind(const void *material, int translation)
{
	if (material == nullptr) return kSlotWhite;
	return translation == kBrightmapTranslation ? kSlotBrightmap : kSlotMaterial;
}

}} // namespace zx::hwrender
