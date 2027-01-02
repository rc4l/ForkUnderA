// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>

#include "features/hwrender/computation/materialslots_compute.h"

using namespace zx::hwrender;

// [Doruk-Aksoy] A desktop driver's limits run to the millions, so the array takes its full kMaxMaterialSlots.
TEST(MaterialSlots, ADesktopDeviceGetsTheWholeArray)
{
	const DescriptorLimits big = { 1048576, 1048576, 4294967295u, 1048576, 1048576 };
	EXPECT_EQ((unsigned)kMaxMaterialSlots, ComputeMaterialSlotCapacity(big));
}

// [rc4l] The smallest of the five limits decides, less what the stage binds beside the array.
TEST(MaterialSlots, TheSmallestLimitDecidesLessTheStagesOtherResources)
{
	EXPECT_EQ(1024u - kOtherStageResources, ComputeMaterialSlotCapacity({ 1024, 1048576, 1048576, 1048576, 1048576 }));
	EXPECT_EQ(2048u - kOtherStageResources, ComputeMaterialSlotCapacity({ 1048576, 1048576, 1048576, 1048576, 2048 }));
	EXPECT_EQ(500u - kOtherStageResources, ComputeMaterialSlotCapacity({ 1048576, 500, 1048576, 1048576, 1048576 }));
}

// [rc4l] The Vulkan minimum (16 sampled images a stage) leaves nothing worth an array, so bindless is off and every material gets its own binding.
TEST(MaterialSlots, ASmallDeviceTurnsBindlessOff)
{
	EXPECT_EQ(0u, ComputeMaterialSlotCapacity({ 16, 16, 128, 96, 96 }));
	EXPECT_EQ(0u, ComputeMaterialSlotCapacity({ 0, 0, 0, 0, 0 }));
	EXPECT_EQ(0u, ComputeMaterialSlotCapacity({ kMinMaterialSlots + kOtherStageResources - 1, 4096, 4096, 4096, 4096 }));
	EXPECT_EQ((unsigned)kMinMaterialSlots, ComputeMaterialSlotCapacity({ kMinMaterialSlots + kOtherStageResources, 4096, 4096, 4096, 4096 }));
}

// [Doruk-Aksoy] A cap cuts every limit above it, one below leaves a limit alone, and none leaves the device's own size.
TEST(MaterialSlots, ACapDrawsAsASmallerDeviceWould)
{
	const DescriptorLimits big = { 1048576, 1048576, 4294967295u, 1048576, 1048576 };
	EXPECT_EQ((unsigned)kMaxMaterialSlots, ComputeCappedSlotCapacity(big, 0));
	EXPECT_EQ((unsigned)kMaxMaterialSlots, ComputeCappedSlotCapacity(big, -5));
	EXPECT_EQ(1024u - kOtherStageResources, ComputeCappedSlotCapacity(big, 1024));
	EXPECT_EQ(500u - kOtherStageResources, ComputeCappedSlotCapacity({ 1048576, 500, 1048576, 1048576, 1048576 }, 1024));
	EXPECT_EQ(0u, ComputeCappedSlotCapacity(big, 16));
}

TEST(MaterialSlots, DefinesGoRightAfterTheVersionLine)
{
	EXPECT_EQ("#version 450\n#define N 7\nvoid main() {}\n", ComputeShaderWithDefines("#version 450\nvoid main() {}\n", "#define N 7\n"));
	EXPECT_EQ("#version 450", ComputeShaderWithDefines("#version 450", "#define N 7\n"));
}

// [rc4l] A device with the array declares it at its size; one without gets a legal size and no FUA_BINDLESS, so the shaders leave the array out.
TEST(MaterialSlots, TheShaderDefinesFollowTheArray)
{
	EXPECT_EQ("#define FUA_MAT_SLOTS 4096\n#define FUA_BINDLESS 1\n", ComputeMaterialShaderDefines(4096, true));
	EXPECT_EQ("#define FUA_MAT_SLOTS 1\n", ComputeMaterialShaderDefines(0, true));
	EXPECT_EQ("#define FUA_MAT_SLOTS 1\n", ComputeMaterialShaderDefines(0, false));
}

// [Doruk-Aksoy] A scene drawing with a binding per material keeps the size, which the traced mirror's own array is declared at, but not FUA_BINDLESS, so the scene shaders declare no array nothing writes.
TEST(MaterialSlots, AScenePerMaterialLeavesTheArrayOut)
{
	EXPECT_EQ("#define FUA_MAT_SLOTS 4096\n", ComputeMaterialShaderDefines(4096, false));
}

// [Doruk-Aksoy] Every slot of the array stays itself, and one past it or below it reads slot 0.
TEST(MaterialSlots, ASlotOutsideTheArrayIsHeldToSlotZero)
{
	EXPECT_EQ(0, ComputeHeldSlot(0, 8192));
	EXPECT_EQ(8191, ComputeHeldSlot(8191, 8192));
	EXPECT_EQ(0, ComputeHeldSlot(8192, 8192));
	EXPECT_EQ(0, ComputeHeldSlot(30000, 8192));
	EXPECT_EQ(0, ComputeHeldSlot(-1, 8192));
	EXPECT_EQ(0, ComputeHeldSlot(5, 1));
}

// [Doruk-Aksoy] A game translation is filed under its palette, so a redefined one gets a new key while its number stays.
TEST(MaterialSlots, AGameTranslationIsKeyedByItsPalette)
{
	EXPECT_EQ(-12, ComputeSlotTranslation(3, 12));
	EXPECT_EQ(-13, ComputeSlotTranslation(3, 13));
	EXPECT_EQ(0, ComputeSlotTranslation(0, 0));
}

// [Doruk-Aksoy] A key already negated reads back as itself, so a slot's own key normalises to the same slot.
TEST(MaterialSlots, APaletteKeyStaysItself)
{
	EXPECT_EQ(-12, ComputeSlotTranslation(-12, 12));
}

// [Doruk-Aksoy] The brightmap key is kept, though MaterialTranslation reads it as a palette like any negative one.
TEST(MaterialSlots, TheBrightmapKeyIsKept)
{
	EXPECT_EQ(kBrightmapTranslation, ComputeSlotTranslation(kBrightmapTranslation, -kBrightmapTranslation));
}

// [Doruk-Aksoy] A slot with no material is the placeholder whatever its key, the brightmap key reads as the brightmap and every other key as the material.
TEST(MaterialSlots, ASlotsKindFollowsItsMaterialAndKey)
{
	static const int material = 0;
	EXPECT_EQ(kSlotWhite, ComputeSlotKind(nullptr, 0));
	EXPECT_EQ(kSlotWhite, ComputeSlotKind(nullptr, kBrightmapTranslation));
	EXPECT_EQ(kSlotBrightmap, ComputeSlotKind(&material, kBrightmapTranslation));
	EXPECT_EQ(kSlotMaterial, ComputeSlotKind(&material, 0));
	EXPECT_EQ(kSlotMaterial, ComputeSlotKind(&material, -12));
}

// [Doruk-Aksoy] A slot's row starts after the remap entries, eight words a slot, where FUA_LAYER_ROWS_STR says, and the buffer holds every slot's.
TEST(MaterialSlots, LayerRowsFollowTheRemapEntries)
{
	EXPECT_EQ(8192u, ComputeLayerRowWord(0));
	EXPECT_EQ(8192u + 8u * 5u, ComputeLayerRowWord(5));
	EXPECT_EQ(8192u * 9u + 256u * 8u, ComputeSlotRemapWords());
}

// [Doruk-Aksoy] A fua_Material's row follows every slot's own, so no slot's row is ever its, and the buffer holds the last one whole.
TEST(MaterialSlots, AnActorMaterialsRowFollowsTheSlotsRows)
{
	EXPECT_EQ(8192, ComputeActorLayerRow(0));
	EXPECT_EQ(8192 + 255, ComputeActorLayerRow(255));
	EXPECT_EQ(ComputeSlotRemapWords(), ComputeLayerRowWord(ComputeActorLayerRow(kActorLayerRows - 1)) + kLayerRowWords);
}

// [Doruk-Aksoy] The vertex stage is told the word where a fua_Material's textures start, the row's second half, and a shader of no fua_Material is told nothing.
TEST(MaterialSlots, AnActorMaterialsDefineNamesItsTexturesHalfRow)
{
	EXPECT_EQ("#define FUA_ACTOR_LAYER_ROW " + std::to_string(ComputeLayerRowWord(8192 + 3) + 4) + "u\n", ComputeActorLayerRowDefine(3));
	EXPECT_EQ("", ComputeActorLayerRowDefine(-1));
	EXPECT_EQ("", ComputeActorLayerRowDefine(kActorLayerRows));
}

// [Doruk-Aksoy] The fua_Material's textures take the Texture entries in order and blank the rest, while the drawn material's maps before them stay.
TEST(MaterialSlots, AnActorMaterialsTexturesReplaceTheDrawnMaterialsTextureLayers)
{
	static const int own[kLayerRowEntries] = {}, actor[2] = {};
	const void *layers[kLayerRowEntries];
	for (int k = 0; k < kLayerRowEntries; k++) layers[k] = &own[k];
	const void *const mine[] = { &actor[0], &actor[1] };
	ComputeOverlayActorLayers(layers, mine, 2);
	EXPECT_EQ(&own[0], layers[0]);
	EXPECT_EQ(&own[kLayerRowCustom - 1], layers[kLayerRowCustom - 1]);
	EXPECT_EQ(&actor[0], layers[kLayerRowCustom]);
	EXPECT_EQ(&actor[1], layers[kLayerRowCustom + 1]);
	for (int k = kLayerRowCustom + 2; k < kLayerRowEntries; k++) EXPECT_EQ(nullptr, layers[k]) << k;
	ComputeOverlayActorLayers(layers, nullptr, 0);
	for (int k = kLayerRowCustom; k < kLayerRowEntries; k++) EXPECT_EQ(nullptr, layers[k]) << k;
}

// [Doruk-Aksoy] Over a texture shader, its own first Texture layers stay and the material's follow them, the rest blank.
TEST(MaterialSlots, APairKeepsTheBasesTextureLayersFirst)
{
	static const int own[kLayerRowEntries] = {}, actor[2] = {};
	const void *layers[kLayerRowEntries];
	for (int k = 0; k < kLayerRowEntries; k++) layers[k] = &own[k];
	const void *const mine[] = { &actor[0], &actor[1] };
	ComputeOverlayActorLayers(layers, mine, 2, 3);
	for (int k = 0; k < kLayerRowCustom + 3; k++) EXPECT_EQ(&own[k], layers[k]) << k;
	EXPECT_EQ(&actor[0], layers[kLayerRowCustom + 3]);
	EXPECT_EQ(&actor[1], layers[kLayerRowCustom + 4]);
	for (int k = kLayerRowCustom + 5; k < kLayerRowEntries; k++) EXPECT_EQ(nullptr, layers[k]) << k;
}

// [Doruk-Aksoy] A pair's vertex stage is also told how many of the base's own Texture layers come first; none says nothing more.
TEST(MaterialSlots, APairsDefineCarriesTheBasesLayerCount)
{
	const std::string row = "#define FUA_ACTOR_LAYER_ROW " + std::to_string(ComputeLayerRowWord(8192 + 3) + 4) + "u\n";
	EXPECT_EQ(row + "#define FUA_ACTOR_LAYER_SHIFT 2\n", ComputeActorLayerRowDefine(3, 2));
	EXPECT_EQ(row, ComputeActorLayerRowDefine(3, 0));
	EXPECT_EQ("", ComputeActorLayerRowDefine(-1, 2));
}

// [Doruk-Aksoy] Two slots a word, the even layer low, the spare entry carrying its word instead of a slot, and nothing below zero.
TEST(MaterialSlots, ALayerRowPacksTwoSlotsAWord)
{
	int slots[kLayerRowEntries] = { 0 };
	slots[0] = 3; slots[1] = 4; slots[6] = 0x1234; slots[7] = 99; slots[8] = 8191; slots[15] = -2;
	unsigned row[kLayerRowWords];
	ComputeLayerRow(slots, 0xabcdu, row);
	EXPECT_EQ(3u | (4u << 16), row[0]);
	EXPECT_EQ(0u, row[1]);
	EXPECT_EQ(0x1234u | (0xabcdu << 16), row[3]);
	EXPECT_EQ(8191u, row[4]);
	EXPECT_EQ(0u, row[7]);
}

// [Doruk-Aksoy] Without the array a row only marks the layers a material has, as 1, and still carries its specular word in the spare entry.
TEST(MaterialSlots, APresenceRowMarksEachLayerAMaterialHas)
{
	bool present[kLayerRowEntries] = {};
	present[0] = present[1] = present[8] = present[15] = true;
	present[kLayerSpareEntry] = true;
	unsigned row[kLayerRowWords];
	ComputeLayerPresenceRow(present, 0x0503u, row);
	EXPECT_EQ(0x00010001u, row[0]);
	EXPECT_EQ(0u, row[1]);
	EXPECT_EQ(0x05030000u, row[3]);
	EXPECT_EQ(1u, row[4]);
	EXPECT_EQ(0x00010000u, row[7]);
}

// [Doruk-Aksoy] Layers bound one by one: the row block first, then a texture per entry but the spare on the bindings after it, each sampled, sized and fetched by its layer through uTex's sampler and read by fuaLayerKeep.
TEST(MaterialSlots, LayersBoundOneByOneDeclareEveryEntryButTheSpare)
{
	EXPECT_EQ("uLayer3", ComputeLayerBindingName(3));
	const std::string g = ComputeLayerBindingsGlsl(16);
	EXPECT_EQ(0u, g.find("layout(std140, binding = 16) uniform MaterialLayers { uvec4 uLayerRow0; uvec4 uLayerRow1; };\n"));
	EXPECT_NE(std::string::npos, g.find("layout(binding = 17) uniform texture2D uLayer0;\n"));
	EXPECT_NE(std::string::npos, g.find("layout(binding = 23) uniform texture2D uLayer6;\n"));
	EXPECT_NE(std::string::npos, g.find("layout(binding = 24) uniform texture2D uLayer8;\n"));
	EXPECT_NE(std::string::npos, g.find("layout(binding = 31) uniform texture2D uLayer15;\n"));
	EXPECT_EQ(std::string::npos, g.find("uLayer7"));
	EXPECT_NE(std::string::npos, g.find("    case 0: return texture(sampler2D(uLayer0, uTex_sampler), uv);\n"));
	EXPECT_NE(std::string::npos, g.find("    case 15: return textureSize(sampler2D(uLayer15, uTex_sampler), lod);\n"));
	EXPECT_NE(std::string::npos, g.find("    case 8: return texelFetch(sampler2D(uLayer8, uTex_sampler), p, lod);\n"));
	EXPECT_EQ(std::string::npos, g.find("case 7:"));
	EXPECT_NE(std::string::npos, g.find("    }\n    return ivec2(1);\n}\n"));
	EXPECT_NE(std::string::npos, g.find("vec4 fuaLayerKeep(vec2 uv) {\n    vec4 k = vec4(uLayerRow0 + uLayerRow1);\n    k += texture(sampler2D(uLayer0, uTex_sampler), uv);\n"));
	EXPECT_NE(std::string::npos, g.find("    k += texture(sampler2D(uLayer15, uTex_sampler), uv);\n    return k;\n}\n"));
}

// [Doruk-Aksoy] One sampler serves every layer, as Direct3D's sixteen sampler slots cannot hold one each beside the scene's own.
TEST(MaterialSlots, LayersBoundOneByOneDeclareNoSamplerOfTheirOwn)
{
	EXPECT_EQ(std::string::npos, ComputeLayerBindingsGlsl(16).find("uniform sampler"));
}
