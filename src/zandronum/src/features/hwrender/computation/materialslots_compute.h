// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] How many textures the bindless material array holds on the device in hand, and the shader source that declares it.
// [Doruk-Aksoy] And the translation key each slot is filed under.

#ifndef ZX_MATERIALSLOTS_COMPUTE_H
#define ZX_MATERIALSLOTS_COMPUTE_H

#include <string>

namespace zx { namespace hwrender {

// [rc4l] The most the array is ever given, past what content plausibly asks for (a nine-PWAD Whodunit load wants 835), the fewest worth keeping bindless for, and what the rest of a fragment stage may bind beside it.
// [Doruk-Aksoy] 8192, since slots a level no longer draws are given to new keys and the array need only hold what it draws at once (DnD peaked at 3,632 keys in 5 s).
enum { kMaxMaterialSlots = 8192, kMinMaterialSlots = 64, kOtherStageResources = 32 };

// [rc4l] The translation a brightmap's slot is filed under: no real one is this, so a material and its brightmap never share a slot.
static const int kBrightmapTranslation = -0x7fffffff;

// [Doruk-Aksoy] The key a slot or binding files `translation` under: a brightmap's as given, any other as its palette's index negated (`contentIndex`, MaterialTranslation's), since a game translation keeps its number while its colours change.
int ComputeSlotTranslation(int translation, int contentIndex);

// [Doruk-Aksoy] What a slot holds: the white placeholder (no material), a material in its translation, or a material's brightmap.
enum SlotKind { kSlotWhite, kSlotMaterial, kSlotBrightmap };

// [Doruk-Aksoy] The kind of slot a material and translation key make.
SlotKind ComputeSlotKind(const void *material, int translation);

// [rc4l] The Vulkan limits a fragment stage's sampler array counts against, as VkPhysicalDeviceLimits names them.
struct DescriptorLimits
{
	unsigned perStageSampledImages, perStageSamplers, perStageResources;
	unsigned setSampledImages, setSamplers;
};

// [rc4l] The array's size: the smallest limit less what the stage binds beside it, at most kMaxMaterialSlots, and 0 (bindless off, a binding per material instead) when that leaves fewer than kMinMaterialSlots.
unsigned ComputeMaterialSlotCapacity(const DescriptorLimits &limits);

// [Doruk-Aksoy] The array's size on a device whose limits are each cut to cap first, as a smaller device's would be; a cap of 0 or less leaves them as they are.
unsigned ComputeCappedSlotCapacity(const DescriptorLimits &limits, int cap);

// [rc4l] GLSL `source` with `defines` inserted after its first line, the #version a shader must start with; a source with no line break is returned as it was.
std::string ComputeShaderWithDefines(const char *source, const std::string &defines);

// [rc4l] The defines every backend shader is compiled with: the array's size, at least one so a declaration stays legal, and FUA_BINDLESS where the device has the array at all.
// [Doruk-Aksoy] ...and the scene draws with it (`array`), since a binding per material leaves a declared array unwritten.
std::string ComputeMaterialShaderDefines(unsigned slots, bool array);

// [Doruk-Aksoy] A slot as the shaders hold it inside an array of `slots` entries (fuaHeldSlot, line for line), 0 for one outside, since a card that reads past its descriptors can hang.
int ComputeHeldSlot(int slot, unsigned slots);

// [Doruk-Aksoy] A material slot's layer row: sixteen 16-bit entries (a GLDEFS material's layer slots, features/hwshaders MaterialLayer), two a word, the low half first, as FUA_MATERIAL_GLSL's fuaLayerSlot unpacks them.
enum { kLayerRowEntries = 16, kLayerRowWords = 8, kLayerSpareEntry = 7 };

// [Doruk-Aksoy] The layer entries from which a GLDEFS `Texture` line's layers start (features/hwshaders kLayerCustom), the row's second half.
enum { kLayerRowCustom = 8 };

// [Doruk-Aksoy] Rows after the slots' own, one per fua_Material (actormaterials kMaxActorMaterials), holding the slots of its `Texture` lines.
enum { kActorLayerRows = 256 };

// [Doruk-Aksoy] Where slot's row starts in SlotRemap, after its kMaxMaterialSlots remap entries (FUA_LAYER_ROWS_STR), and the buffer's size in words with every row, the fua_Materials' included.
unsigned ComputeLayerRowWord(int slot);
unsigned ComputeSlotRemapWords();

// [Doruk-Aksoy] The row fua_Material `actorMaterial` keeps its textures' slots in, past every slot's own, as ComputeLayerRowWord numbers rows.
int ComputeActorLayerRow(int actorMaterial);

// [Doruk-Aksoy] The define a fua_Material's vertex stage reads its textures' half row at (FUA_ACTOR_LAYER_ROW, a word in SlotRemap), or nothing for -1.
// [Doruk-Aksoy] Over a texture shader with `shift` Texture lines of its own, FUA_ACTOR_LAYER_SHIFT keeps those first and puts the material's after them.
std::string ComputeActorLayerRowDefine(int actorMaterial, int shift = 0);

// [Doruk-Aksoy] A drawn material's layers with a fua_Material's `count` textures in place of its own `Texture` layers, NULL past them, so neither leaks into the other.
// [Doruk-Aksoy] Over a texture shader, its first `offset` Texture layers stay and the material's follow them.
void ComputeOverlayActorLayers(const void *(&layers)[kLayerRowEntries], const void *const *actor, int count, int offset = 0);

// [Doruk-Aksoy] The row for a material's layer slots, its spare entry carrying `spare` (features/hwshaders ComputeSpecularWord) in place of a slot.
void ComputeLayerRow(const int (&slots)[kLayerRowEntries], unsigned spare, unsigned (&row)[kLayerRowWords]);

// [Doruk-Aksoy] Where there is no array the row says only which layers a material has, 1 for each, since its layers are bound one by one.
void ComputeLayerPresenceRow(const bool (&present)[kLayerRowEntries], unsigned spare, unsigned (&row)[kLayerRowWords]);

// [Doruk-Aksoy] The line in the scene shaders that ShaderText replaces with ComputeLayerBindingsGlsl, or with nothing where the array carries the layers.
#define FUA_LAYER_BINDINGS_MARKER "//FUA_LAYER_BINDINGS\n"

// [Doruk-Aksoy] The first binding the scene stages leave free past the flat heights (16), where the row block goes and the layers' textures follow.
enum { kLayerBindingsFirst = 17 };

// [Doruk-Aksoy] The uniform block holding a material's row where its layers are bound one by one.
static const char kLayerRowBlock[] = "MaterialLayers";

// [Doruk-Aksoy] A layer's texture where layers are bound one by one ("uLayer3"); every row entry but the spare has one.
std::string ComputeLayerBindingName(int layer);

// [Doruk-Aksoy] The GLSL for layers bound one by one from firstBinding: the row block, a texture per entry but the spare, sampling, size and fetch by layer, and fuaLayerKeep, which reads them all so a compiler keeps every binding the plain pipeline shares with GLDEFS ones.
std::string ComputeLayerBindingsGlsl(int firstBinding);

}} // namespace zx::hwrender

#endif // ZX_MATERIALSLOTS_COMPUTE_H
