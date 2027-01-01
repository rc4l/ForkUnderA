// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The world pipelines and what binds to them: the bindless material array and its slots, animated slots, and the per-material bindings.

#include "features/hwshaders/hwshaders.h"   // [rc4l] the GLDEFS shader list
#include "features/hwshaders/computation/hwshader_compute.h"
#include "features/actormaterials/computation/actormaterial_compute.h"   // [Doruk-Aksoy] the actor uniform rows' most
#include "features/actormaterials/actormaterials.h"   // [Doruk-Aksoy] SetMaterialTaken, MaterialIndex
#include "features/hwrender/computation/materialindex_compute.h"
#include "features/hwrender/computation/bindingkey_compute.h"   // [Doruk-Aksoy] the material bindings by key
#include "features/hwrender/computation/slotreport_compute.h"   // [Doruk-Aksoy] the slots' working set
#include "features/hwrender/computation/slotrecycle_compute.h"   // [Doruk-Aksoy] which slot gives way, which a fill writes
#include "features/hwrender/computation/retiredbindings_compute.h"   // [Doruk-Aksoy] RetiredBindings
#include "features/hwrender/computation/resourcestate_compute.h"   // [Doruk-Aksoy] ComputeBufferReadState
#include "features/hwrender/computation/levelbindings_compute.h"   // [Doruk-Aksoy] the level's buffers on each binding
#include "features/levelmesh/flatmesh.h"   // [Doruk-Aksoy] LevelLifts, how many entries the lift table holds
#include "features/levelmesh/computation/lift_compute.h"
#include "features/hwrender/computation/shaderbatch_compute.h"   // [Doruk-Aksoy] ComputeUserShadersSettled
#include "features/hwrender/computation/glwarm_compute.h"   // [Doruk-Aksoy] a launch's GL programs linked by helper processes
#include "features/hwrender/computation/shaderjob_compute.h"   // [Doruk-Aksoy] ComputeAsksToTake
#include "features/hwrender/computation/pairhold_compute.h"   // [Doruk-Aksoy] what an actor draws while its pair is built
#include "features/hwrender/diligent/dgplatform.h"   // [Doruk-Aksoy] Fua_StartHelper
#include "features/hwrender/diligent/dgreport.h"   // [Doruk-Aksoy] DgReport
#include "features/hwrender/diligent/dgscene_internal.h"
#include "features/hwrender/computation/dynlayout_compute.h"   // [rc4l] ComputeDynWordsCapacity
#include "features/hwrender/computation/sectorlitrecord_compute.h"
#include "features/hwrender/diligent/dgscene_glsl.h"   // [rc4l] the world pass's shaders
#include "features/telemetry/telemetry.h"   // [Doruk-Aksoy] load/user_shaders
#include "features/handoff/seam.h"   // [Doruk-Aksoy] render/pairasks

#include <string.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <iterator>
#include <map>
#include <vector>
#include <set>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include "w_wad.h"   // [rc4l] the shader lumps
#include "cmdlib.h"   // [Doruk-Aksoy] FileExists

// [rc4l] Off makes every commit in a draw loop check every resource again, the old cost, for an A/B in one session.
CVAR(Bool, fua_dg_loopcommits, true, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)
// [Doruk-Aksoy] Translucent and additive sprites drawn by one premultiplied pipeline, each by its own blend, so the sorted pass switches less; a colour differs by at most one level from off, which the Video Mode menu offers.
CVAR(Bool, fua_dg_premulblend, true, CVAR_ARCHIVE | CVAR_GLOBALCONFIG)
EXTERN_CVAR(Float, r_texture_filter_anisotropic)
// [Doruk-Aksoy] Off makes pipelines one after another, and a frame first drawing with a GLDEFS shader's pipeline wait for it rather than draw that piece plain until it is ready.
CVAR(Bool, fua_dg_async_pipelines, true, CVAR_ARCHIVE)

namespace zx { namespace hwrender {

// [rc4l] One SRB per material, not one SRB re-pointed per draw.
//
// The draw loop used to do `var->Set(srv); CommitShaderResources(srb); Draw();` in a loop over a
// single shared SRB, which is a natural-looking way to write it and is wrong. A MUTABLE shader
// variable is baked into the SRB's descriptor set when the SRB is committed; re-setting it between
// draws inside one command buffer does not produce a new descriptor set, so every batch in the frame
// ends up sampling whichever texture the set last held. The whole world rendered in a single
// repeating texture -- and it looked *plausible*, because Doom levels reuse textures heavily.
//
// Ownership is explicit: ZDoom's TArray moves its storage with realloc, which is not safe for a
// refcounting smart pointer, so the SRBs are held as raw AddRef'd pointers and released by hand on
// re-upload. (Storing RefCntAutoPtr in a TArray crashed on the first upload.)
static TArray<Diligent::IShaderResourceBinding *> g_batchSRBs;

void ReleaseBatchSRBs()
{
	for (unsigned i = 0; i < g_batchSRBs.Size(); i++)
		if (g_batchSRBs[i]) g_batchSRBs[i]->Release();
	g_batchSRBs.Clear();
}

// [rc4l] Material -> SRB, cached for the life of the level.
//
// The static path can build its SRBs once at upload, but the dynamic path (sprites) sees a different
// set of materials every frame, and creating SRBs per frame would allocate descriptor sets at 60 Hz.
// Keyed on the FMaterial pointer, which is stable per level.
// [rc4l] Keyed on (PSO, material), not material alone: an SRB is created from a pipeline and is only
// valid with it, so the translucent and additive passes need their own even for the same texture.
// [Doruk-Aksoy] Each material's binding by (material, pipeline, -, translation), hashed since a modded level makes thousands and the 2D pass asks each time its material changes.
static std::unordered_map<zx::hwrender::BindingKey, Diligent::IShaderResourceBinding *, zx::hwrender::BindingKeyHash> g_matSRBs;

// [Doruk-Aksoy] The key the slot table and the bindings file a translation under, so redefined colours get their own slot or binding rather than the old one's.
static int SlotKey(int translation)
{
	return zx::hwrender::ComputeSlotTranslation(translation, zx::materials::MaterialTranslation(translation));
}

int TranslationSlotKey(int translation) { return SlotKey(translation); }

bool LayersBoundWithMaterial()
{
	return DeviceTraits().bindsEachMaterial;
}

// [Doruk-Aksoy] The layer textures' names where they are bound with the material (ComputeLayerBindingName), made once so a pipeline's layout can point at them.
static const std::vector<std::string> &LayerBindingNames()
{
	static const std::vector<std::string> names = [] {
		std::vector<std::string> n;
		for (int l = 0; l < zx::hwrender::kLayerRowEntries; l++)
			if (l != zx::hwrender::kLayerSpareEntry) n.push_back(zx::hwrender::ComputeLayerBindingName(l));
		return n;
	}();
	return names;
}

static_assert(zx::hwrender::kLayerRowCustom == zx::hwshaders::kLayerCustom && zx::hwrender::kLayerRowEntries == zx::hwshaders::kLayerCount,
	"a layer row's Texture half is features/hwshaders' kLayerCustom..kLayerCount");
static_assert(zx::hwrender::kActorLayerRows == zx::actormaterials::kMaxActorMaterials, "a layer row for every fua_Material");

// [Doruk-Aksoy] fua_Material actorMaterial's Texture lines as materials, in order, and how many it has.
static int ActorLayers(int actorMaterial, const void *(&out)[zx::hwrender::kLayerRowEntries - zx::hwrender::kLayerRowCustom])
{
	const int count = std::min(zx::hwshaders::ActorMaterialTextureCount(actorMaterial), zx::hwrender::kLayerRowEntries - zx::hwrender::kLayerRowCustom);
	for (int i = 0; i < count; i++) out[i] = zx::materials::ActorMaterialLayer(actorMaterial, i);
	return count;
}

// [Doruk-Aksoy] Each layer a GLDEFS material reads by row entry, NULL where it has none; false, with none, for a material without a GLDEFS shader.
// [Doruk-Aksoy] Drawn under a fua_Material with Texture lines (actorMaterial), those take the Texture layers in place of the material's own.
// [Doruk-Aksoy] Over a texture shader (actorOffset, ActorLayerOffset), the material's own first Texture layers stay and the fua_Material's follow.
static bool GldefsLayers(const void *material, const void *(&layers)[zx::hwrender::kLayerRowEntries], int actorMaterial = -1, int actorOffset = 0)
{
	for (const void *&l : layers) l = NULL;
	int warp = 0, userShader = -1;
	float speed = 0;
	const bool gldefs = zx::materials::MaterialShading(material, warp, userShader, speed) && userShader >= 0;
	if (gldefs && zx::materials::MaterialHasLayers(material))
		for (int k = 0; k < zx::hwrender::kLayerRowEntries; k++)
			if (k != zx::hwrender::kLayerSpareEntry) layers[k] = zx::materials::MaterialLayer(material, k);
	if (actorMaterial < 0) return gldefs;
	const void *actor[zx::hwrender::kLayerRowEntries - zx::hwrender::kLayerRowCustom];
	zx::hwrender::ComputeOverlayActorLayers(layers, actor, ActorLayers(actorMaterial, actor), actorOffset);
	return true;
}

// [Doruk-Aksoy] Each distinct row of where a material's layers are bound with it (ComputeLayerPresenceRow), shared by every material it describes, so the many without layers share one; made once a level.
static std::map<std::array<unsigned, zx::hwrender::kLayerRowWords>, Diligent::RefCntAutoPtr<Diligent::IBuffer>> g_layerRowBufs;

static Diligent::IBuffer *LayerRowBuffer(const void *material, int actorMaterial, int actorOffset)
{
	const void *layers[zx::hwrender::kLayerRowEntries];
	const bool gldefs = GldefsLayers(material, layers, actorMaterial, actorOffset);
	bool present[zx::hwrender::kLayerRowEntries];
	for (int k = 0; k < zx::hwrender::kLayerRowEntries; k++) present[k] = layers[k] != NULL;
	unsigned row[zx::hwrender::kLayerRowWords];
	zx::hwrender::ComputeLayerPresenceRow(present, gldefs ? zx::materials::MaterialSpecularWord(material) : 0u, row);
	std::array<unsigned, zx::hwrender::kLayerRowWords> key;
	std::copy(row, row + zx::hwrender::kLayerRowWords, key.begin());
	Diligent::RefCntAutoPtr<Diligent::IBuffer> &buf = g_layerRowBufs[key];
	if (buf) return buf;
	Diligent::BufferDesc d;
	d.Name = "fua material layer row";
	d.Size = sizeof(row);
	d.Usage = Diligent::USAGE_IMMUTABLE;
	d.BindFlags = Diligent::BIND_UNIFORM_BUFFER;
	Diligent::BufferData data(row, sizeof(row));
	CreateDeviceBuffer(d, &data, &buf);
	return buf;
}

// [Doruk-Aksoy] Where GL has no array, a GLDEFS material's layers and row are bound with it, black and absent where it has none.
static void BindLayersWithMaterial(Diligent::IShaderResourceBinding *srb, const void *material, int actorMaterial, int actorOffset)
{
	auto *rv = srb->GetVariableByName(Diligent::SHADER_TYPE_PIXEL, zx::hwrender::kLayerRowBlock);
	if (rv == NULL) return;
	if (Diligent::IBuffer *row = LayerRowBuffer(material, actorMaterial, actorOffset)) rv->Set(row);
	const void *layers[zx::hwrender::kLayerRowEntries];
	GldefsLayers(material, layers, actorMaterial, actorOffset);
	for (int k = 0; k < zx::hwrender::kLayerRowEntries; k++)
	{
		if (k == zx::hwrender::kLayerSpareEntry) continue;
		auto *v = srb->GetVariableByName(Diligent::SHADER_TYPE_PIXEL, zx::hwrender::ComputeLayerBindingName(k).c_str());
		if (v == NULL) continue;
		Diligent::ITextureView *view = layers[k] != NULL ? GetMaterialSRV(layers[k], 0) : GetBrightmapSRV(NULL);
		if (view) v->Set(view);
	}
}

// [Doruk-Aksoy] What a binding's key holds for the fua_Material whose Texture lines it binds, one identity each, NULL for none.
// [Doruk-Aksoy] ...and for each place those lines start after a texture shader's own (actorOffset), since a pair shares the plain pipeline's bindings.
static const void *ActorLayerIdentity(int actorMaterial, int actorOffset)
{
	static const int kOffsets = zx::hwshaders::kLayerCount - zx::hwshaders::kLayerCustom;
	static const char identities[zx::actormaterials::kMaxActorMaterials * kOffsets] = {};
	if (actorMaterial < 0 || actorMaterial >= zx::actormaterials::kMaxActorMaterials || actorOffset < 0 || actorOffset >= kOffsets) return NULL;
	return &identities[actorMaterial * kOffsets + actorOffset];
}

Diligent::IShaderResourceBinding *GetMaterialSRB(Diligent::IPipelineState *pso,
	const void *material, int translation, int actorMaterial, int actorOffset)
{
	if (!pso) return NULL;
	translation = SlotKey(translation);
	const zx::hwrender::BindingKey key = { material, pso, ActorLayerIdentity(actorMaterial, actorOffset), translation };
	const auto found = g_matSRBs.find(key);
	if (found != g_matSRBs.end()) return found->second;

	Diligent::IShaderResourceBinding *srb = NULL;
	pso->CreateShaderResourceBinding(&srb, true);
	if (srb)
	{
		BindLevelBuffers(srb);
		if (auto *v = srb->GetVariableByName(Diligent::SHADER_TYPE_PIXEL, "uTex"))
			v->Set(GetMaterialSRV(material, translation));
		// [rc4l] Every material gets a brightmap, black when it has none, so the shader needs no
		// flag and no second pipeline permutation. See GetBrightmapSRV.
		//
		// Reported once rather than assumed: an unbound sampler reads UNDEFINED, which in practice is
		// whatever texture was bound last, and adding that to the fragment saturates every bright
		// surface to white. "The variable was not found" and "the black texture failed to create"
		// both produce exactly that, and neither says anything on its own.
		{
			auto *v = srb->GetVariableByName(Diligent::SHADER_TYPE_PIXEL, "uBrightmap");
			Diligent::ITextureView *bmv = GetBrightmapSRV(material);
			static bool reported = false;
			if (!reported)
			{
				reported = true;
				zx::hwrender::DgReport("Diligent brightmap: variable %s, black texture %s\n",
					v ? "FOUND" : "MISSING (sampler will be unbound)",
					bmv ? "ok" : "FAILED TO CREATE");
			}
			if (v && bmv) v->Set(bmv);
		}
		// [Doruk-Aksoy] A 2D draw's GLDEFS Texture lines, each its own texture untranslated, and black where the material has none (GetBrightmapSRV's placeholder).
		for (int i = 0; i < zx::hwshaders::kLayerCount - zx::hwshaders::kLayerCustom; i++)
		{
			char name[16];
			snprintf(name, sizeof(name), "uExtra%d", i);
			auto *v = srb->GetVariableByName(Diligent::SHADER_TYPE_PIXEL, name);
			if (v == NULL) continue;
			const void *layer = zx::materials::MaterialLayer(material, zx::hwshaders::kLayerCustom + i);
			Diligent::ITextureView *view = layer != NULL ? GetMaterialSRV(layer, 0) : GetBrightmapSRV(NULL);
			if (view) v->Set(view);
		}
		BindLayersWithMaterial(srb, material, actorMaterial, actorOffset);
	}
	g_matSRBs.emplace(key, srb);
	return srb;
}

// [rc4l] The scene pipeline a static batch draws with.
void SetBlendEquation(Diligent::RenderTargetBlendDesc &rt, int blend)
{
	static const Diligent::BLEND_FACTOR kFactor[] = { Diligent::BLEND_FACTOR_SRC_ALPHA, Diligent::BLEND_FACTOR_INV_SRC_ALPHA,
		Diligent::BLEND_FACTOR_ONE, Diligent::BLEND_FACTOR_DEST_COLOR, Diligent::BLEND_FACTOR_ZERO, Diligent::BLEND_FACTOR_SRC_COLOR,
		Diligent::BLEND_FACTOR_INV_SRC_COLOR, Diligent::BLEND_FACTOR_INV_DEST_COLOR };
	static const Diligent::BLEND_OPERATION kOp[] = { Diligent::BLEND_OPERATION_ADD, Diligent::BLEND_OPERATION_SUBTRACT,
		Diligent::BLEND_OPERATION_REV_SUBTRACT };
	const zx::hwrender::BlendEquation e = zx::hwrender::ComputeBlendEquation(blend);
	rt.BlendEnable = true;
	rt.SrcBlend = kFactor[e.src];
	rt.DestBlend = kFactor[e.dst];
	rt.BlendOp = kOp[e.op];
	rt.SrcBlendAlpha = Diligent::BLEND_FACTOR_ONE;
	rt.DestBlendAlpha = Diligent::BLEND_FACTOR_INV_SRC_ALPHA;
	rt.BlendOpAlpha = Diligent::BLEND_OPERATION_ADD;
}

Diligent::IPipelineState *BatchPSO(int blend)
{
	return g_pso.world[ComputeBatchPipeline(blend)].RawPtr();
}

// [rc4l] A batch's binding, made again for the frame it last resolved to whenever a flush, a resize or a minimise dropped it.
Diligent::IShaderResourceBinding *BatchSRB(SceneBatch &b)
{
	// [Doruk-Aksoy] While the material array carries the world a batch draws with the world binding, so none of its own is made, each of which holds the whole array.
	if (BindlessActive()) return WorldSRB(BatchPSO(b.blend));
	if (b.srb == NULL) b.srb = GetMaterialSRB(BatchPSO(b.blend), b.resolved);
	return b.srb;
}

// [rc4l] The material slot table: the level's textures, numbered.
//
// Slot 0 is always the white placeholder, so an overflow or an unresolvable material draws white
// rather than drawing whatever happens to be in slot 0.
//
// Keyed on (material, translation) for the same reason GetMaterialSRV is: a translated sprite is a
// different image of the same material, and giving them one slot paints the marine's armour on his
// twin.
// [rc4l] 512, and the number is not arbitrary.
//
// Sunder MAP16 uses 198 materials, so 256 is close enough to the cap to be a trap. The cost is
// slots x 13 pipelines = 6656 combined-image-sampler descriptors, and the ceiling this hit before
// -- 64 slots x 149 per-material bindings = 9536 worked, 128 x 149 = 19072 killed the device --
// puts the limit above 9.5k. 6656 sits under it with room, and does not move when a level has more
// materials, which is the whole difference between this shape and the one that failed.
// [rc4l] How many materials one bindless array holds -- and 512 was not enough for real content.
//
// Sunder and the eon maps fit in 512 comfortably, so every measurement in this work was taken with
// bindless ON and nothing suggested the cap mattered. A nine-PWAD Whodunit load wants 835, and past
// the cap MaterialSlotFor gives up and returns slot 0, which turns bindless OFF for the whole level:
// the world went from ONE draw call to 670, sprites from bindless to a descriptor binding each, and
// submit from 2.85 ms to 3.82. It is the loudest failure mode in the backend and it is a constant.
//
// 4096 is chosen to be past what content plausibly asks for rather than tuned to 835. The cost is a
// larger descriptor array, not a larger frame -- the array is sized once and indexed per pixel.
//
// [rc4l] 4096 is the most it is given: SizeMaterialSlots (dgprobe.cpp) sizes it from the device's own
// descriptor limits, which the Vulkan minimum puts far lower than a desktop driver, and a device left
// with too few draws with a binding per material instead of failing pipeline creation.

// [rc4l] `resolved` is what the slot actually POINTS AT, which is not always what it is keyed on.
//
// An animated texture keeps one FMaterial as its identity and swaps which image that resolves to
// every eight tics. The old path re-pointed the batch's binding; here the slot's contents change
// and its key does not, so the geometry never has to know that nukage flows.
static TArray<MatSlot> g_matSlotTable;
// [rc4l] Per slot, the slot showing its texture's current ANIMDEFS frame, on the GPU as SlotRemap; made once, since a static binding cannot follow a replaced buffer.
static Diligent::RefCntAutoPtr<Diligent::IBuffer> g_slotRemapBuf;
static std::vector<unsigned> g_slotRemap;
// [Doruk-Aksoy] Per slot, its GLDEFS material's layer row (ComputeLayerRow), uploaded after the remap entries from the lowest word changed to past the highest.
// [Doruk-Aksoy] Then a row per fua_Material (ComputeActorLayerRow).
static std::vector<unsigned> g_layerRows;
static unsigned g_layerDirtyLo = ~0u, g_layerDirtyHi = 0;

// [Doruk-Aksoy] Every row, empty, and every word of them to upload.
static void ClearLayerRows()
{
	g_layerRows.assign(zx::hwrender::ComputeSlotRemapWords() - zx::hwrender::ComputeLayerRowWord(0), 0u);
	g_layerDirtyLo = 0;
	g_layerDirtyHi = (unsigned)g_layerRows.size();
}

// [Doruk-Aksoy] Row `row` made of these layer slots and spare word, marked for upload when it changed.
static void WriteLayerRow(int row, const int (&slots)[zx::hwrender::kLayerRowEntries], unsigned spare)
{
	if (g_layerRows.empty()) ClearLayerRows();
	unsigned words[zx::hwrender::kLayerRowWords];
	zx::hwrender::ComputeLayerRow(slots, spare, words);
	const unsigned at = (unsigned)row * zx::hwrender::kLayerRowWords;
	if (memcmp(&g_layerRows[at], words, sizeof(words)) == 0) return;
	memcpy(&g_layerRows[at], words, sizeof(words));
	if (at < g_layerDirtyLo) g_layerDirtyLo = at;
	if (at + zx::hwrender::kLayerRowWords > g_layerDirtyHi) g_layerDirtyHi = at + zx::hwrender::kLayerRowWords;
}
static bool g_matSlotOverflow = false;
// [Doruk-Aksoy] An overflow seen and not yet latched (LatchMaterialSlotOverflow), so a frame that overflows still draws with the array its pipelines carry.
static bool g_matSlotOverflowSeen = false;
// The static array copied into the pipelines is only as fresh as the last fill. Anything that
// changes what a slot should point at -- a new material, an animated texture reaching its next
// frame -- raises this, and the next frame refills and rebuilds the world bindings.
static bool g_matSlotsDirty = true;
// [rc4l] The level this table describes. Nothing is filled from it until the scene has been rebuilt
// for that level, because filling means calling GetMaterialSRV -- which CACHES what it makes, keyed
// on the FMaterial address. Doing that with the previous level's pointers, in the window before the
// new level's geometry arrives, teaches the cache things the new level then believes.
static int g_bindlessGen = -1;

// [rc4l] A side index over the slot table, because the table is SCANNED ONCE PER PIECE.
//
// MaterialSlotFor was a linear walk of the table, and every dynamic piece calls it to find out which
// texture it draws with. Sunder MAP16 has 3053 sprites a frame and 335 slots, so that is up to a
// million pointer comparisons a frame -- and it measured as 0.239 ms of the dynamic build's 0.493,
// half of it, and ten times what writing all the vertices costs.
//
// The table stays the source of truth: slot INDICES are what the shader reads, so they cannot move.
// This only answers "which index" without walking. Open addressing (computation/materialindex_compute), cleared with the
// table it indexes -- there are exactly two places that mutate it and both are next to this comment.
static zx::hwrender::MaterialIndex g_matIndex;

static void MatIndexClear()
{
	zx::hwrender::ComputeMaterialIndexClear(g_matIndex);
}

static void MatIndexInsert(const void *material, int translation, int slot)
{
	zx::hwrender::ComputeMaterialIndexInsert(g_matIndex, material, translation, slot);
}

// -1 when absent.
static int MatIndexFind(const void *material, int translation)
{
	return zx::hwrender::ComputeMaterialIndexFind(g_matIndex, material, translation);
}

// [Doruk-Aksoy] Every key the level asked for, each once, and when a dynamic piece last asked for each, so the working set counts keys rather than slots a recycled one has held for several.
static TArray<MatSlot> g_seenKeys;
static zx::hwrender::MaterialIndex g_seenIndex;
static std::vector<zx::hwrender::SlotStamp> g_keyStamps;
static std::vector<int> g_workingSet, g_workingPeaks;
static int g_keysMeasured = 0, g_recycledMeasured = 0;
static const std::vector<double> kWorkingWindowsMs = { 1000, 2000, 5000 };

// [Doruk-Aksoy] The key's place among those seen, added the first time it is asked for.
static int SeenKey(const void *material, int translation)
{
	const int at = zx::hwrender::ComputeMaterialIndexFind(g_seenIndex, material, translation);
	if (at >= 0) return at;
	zx::hwrender::ComputeMaterialIndexInsert(g_seenIndex, material, translation, (int)g_seenKeys.Size());
	MatSlot e; e.material = material; e.translation = translation;
	g_seenKeys.Push(e);
	return (int)g_seenKeys.Size() - 1;
}

// [Doruk-Aksoy] Per slot beside the table: pinned (the white one, or a baked piece's, whose record froze its number), whether it is a baked animated base SlotRemap follows, the dynamic reservation that last used it, its tries at a texture that came back white, and its key's place among those seen (-1 until something asks for the key, since an ANIMDEFS frame takes a slot unasked).
struct SlotState { bool pinned; bool animated; uint32_t reserved; int whiteTries; int seen; };
static std::vector<SlotState> g_slotState;
// [Doruk-Aksoy] Per slot, the table generation that last changed what it holds, which a fill compares with its own.
static std::vector<uint32_t> g_slotChanged;
static uint32_t g_slotGen = 0;
// [Doruk-Aksoy] Counts the dynamic reservations, so a slot either of the last two used, whose records may still be drawn, never gives way.
static uint32_t g_reserveSerial = 1;
// [Doruk-Aksoy] The frame whose fill is made, until whose end no slot may change under the binding it draws with; none between frames.
static uint64_t g_sealedFrame = ~0ull;
// [Doruk-Aksoy] The slots that may give way, least recently reserved first, made the first time a reservation needs one.
static std::vector<int> g_recycleOrder;
static size_t g_recycleNext = 0;
static uint32_t g_recycleOrderFor = 0;
// [Doruk-Aksoy] Slots given to new keys since the level began, and keys refused once none could give way.
static int g_slotsRecycled = 0;
// [Doruk-Aksoy] Every slot written at the next fill, for when the textures behind the slots changed rather than the table.
static bool g_forceFill = true;
static const int kWhiteTries = 120;

static void NoteSlotChanged(int slot)
{
	g_slotChanged[slot] = ++g_slotGen;
	g_slotState[slot].whiteTries = 0;
	g_matSlotsDirty = true;
}

static void Stamp(std::vector<zx::hwrender::SlotStamp> &stamps, int at)
{
	// [Doruk-Aksoy] The clock read once a frame, not once a sprite, since every dynamic piece stamps a frame and the windows need no finer time.
	static long long clockFrame = -1;
	static double clockMs = 0;
	const long long frame = (long long)FrameBeingBuilt();
	if (frame != clockFrame) { clockFrame = frame; clockMs = zx::telemetry::NowNs() / 1e6; }
	if ((int)stamps.size() <= at) stamps.resize(at + 1);
	stamps[at] = { frame, clockMs };
}

// [Doruk-Aksoy] The place among those seen of the key slot holds, looked up the first time anything asks for that key there, or every time for a key left on white slot 0.
static int SeenOf(int slot, const void *material, int key)
{
	if (slot <= 0) return SeenKey(material, key);
	int &seen = g_slotState[slot].seen;
	if (seen < 0) seen = SeenKey(material, key);
	return seen;
}

void NoteDynamicSlotUse(int slot, const void *material, int translation)
{
	if (material == NULL) return;
	const int seen = slot > 0 ? g_slotState[slot].seen : -1;
	Stamp(g_keyStamps, seen >= 0 ? seen : SeenOf(slot, material, SlotKey(translation)));
}

void MeasureSlotWorkingSet()
{
	const long long frame = (long long)FrameBeingBuilt() - 1;
	const double now = zx::telemetry::NowNs() / 1e6;
	g_workingSet.clear();
	zx::hwrender::ComputeWorkingSet(g_keyStamps, frame, now, kWorkingWindowsMs, g_workingSet);
	zx::hwrender::ComputeKeepPeaks(g_workingPeaks, g_workingSet);
	const int keys = (int)g_seenKeys.Size();
	ZX_COUNT("gpu/slots/frame_set", "keys", g_workingSet[0]);
	ZX_COUNT("gpu/slots/window_2s", "keys", g_workingSet[2]);
	ZX_COUNT("gpu/slots/new", "keys", keys > g_keysMeasured ? keys - g_keysMeasured : 0);
	ZX_COUNT("gpu/slots/recycled", "slots", g_slotsRecycled - g_recycledMeasured);
	g_keysMeasured = keys;
	g_recycledMeasured = g_slotsRecycled;
}

// [Doruk-Aksoy] Counts the table's resets, so slots kept for a sprite list are never read against a table made since.
static unsigned int g_slotTableId = 0;
unsigned int MaterialSlotTableId() { return g_slotTableId; }

void ResetMaterialSlots()
{
	g_slotTableId++;
	g_matSlotTable.Clear();
	MatIndexClear();
	MatSlot white; white.material = NULL; white.translation = 0;
	g_matSlotTable.Push(white);
	MatIndexInsert(white.material, white.translation, 0);
	g_slotState.assign(1, SlotState{ true, false, 0, 0, -1 });
	g_slotChanged.assign(1, ++g_slotGen);
	g_seenKeys.Clear();
	zx::hwrender::ComputeMaterialIndexClear(g_seenIndex);
	g_keyStamps.clear();
	g_workingPeaks.clear();
	g_keysMeasured = 0;
	g_recycledMeasured = 0;
	g_slotsRecycled = 0;
	g_recycleOrder.clear();
	g_recycleNext = 0;
	g_recycleOrderFor = 0;
	g_sealedFrame = ~0ull;
	g_matSlotOverflow = false;
	g_matSlotOverflowSeen = false;
	g_matSlotsDirty = true;
	g_forceFill = true;
	ClearLayerRows();
}

// [rc4l] What a slot holds: a material in its translation, or, under kBrightmapTranslation, that material's brightmap (black for none).
Diligent::IDeviceObject *MaterialSlotSRV(const MatSlot &e)
{
	switch (zx::hwrender::ComputeSlotKind(e.material, e.translation))
	{
	case zx::hwrender::kSlotBrightmap: return GetBrightmapSRV(e.material);
	case zx::hwrender::kSlotMaterial: return GetMaterialSRV(e.material, e.translation);
	default: return GetMaterialSRV(NULL, 0);
	}
}

static int PushMaterialSlot(const void *material, int translation, bool pin)
{
	MatSlot e; e.material = material; e.translation = translation;
	g_matSlotTable.Push(e);
	const int slot = (int)g_matSlotTable.Size() - 1;
	MatIndexInsert(material, translation, slot);
	// [Doruk-Aksoy] Reserved by the reservation running, so a key asked for right after it (the piece's own brightmap) cannot take it back.
	g_slotState.push_back(SlotState{ pin, false, g_reserveSerial, 0, -1 });
	g_slotChanged.push_back(0);
	NoteSlotChanged(slot);
	return slot;
}

// [Doruk-Aksoy] The slot that gives way to a new key in a full table, or -1 when none may.
static int RecycleVictim()
{
	if (g_recycleOrderFor != g_reserveSerial)
	{
		std::vector<zx::hwrender::SlotTenure> uses(g_slotState.size());
		for (size_t i = 0; i < uses.size(); i++) uses[i] = { g_slotState[i].pinned, g_slotState[i].reserved };
		g_recycleOrder = zx::hwrender::ComputeRecycleOrder(uses, g_reserveSerial);
		g_recycleNext = 0;
		g_recycleOrderFor = g_reserveSerial;
	}
	while (g_recycleNext < g_recycleOrder.size())
	{
		const int slot = g_recycleOrder[g_recycleNext++];
		if (zx::hwrender::ComputeMayRecycle({ g_slotState[slot].pinned, g_slotState[slot].reserved }, g_reserveSerial)) return slot;
	}
	return -1;
}

// [Doruk-Aksoy] Slot `slot` given to a new key: the old key forgotten, its texture left in the texture cache.
static int RecycleSlot(int slot, const void *material, int translation, bool pin)
{
	MatSlot &e = g_matSlotTable[slot];
	// [Doruk-Aksoy] A slot a destroyed material left holds white's key, which the index files under slot 0, not here.
	if (MatIndexFind(e.material, e.translation) == slot) zx::hwrender::ComputeMaterialIndexErase(g_matIndex, e.material, e.translation);
	e.material = material;
	e.translation = translation;
	MatIndexInsert(material, translation, slot);
	g_slotState[slot] = SlotState{ pin, false, g_reserveSerial, 0, -1 };
	NoteSlotChanged(slot);
	g_slotsRecycled++;
	return slot;
}

static bool SlotsSealed() { return g_sealedFrame == FrameBeingBuilt(); }

// [Doruk-Aksoy] Each slot a destroyed material held shows white until it gives way, so a material made later at its address finds no slot and gets one of its own.
static void ForgetMaterialSlots(const void *material)
{
	for (int slot : zx::hwrender::ComputeMaterialIndexEraseMaterial(g_matIndex, material))
	{
		MatSlot &e = g_matSlotTable[slot];
		e.material = NULL;
		e.translation = 0;
		g_slotState[slot].animated = false;
		g_slotState[slot].reserved = 0;
		g_slotState[slot].seen = -1;
		NoteSlotChanged(slot);
	}
}

void ForgetMaterial(const void *material)
{
	ForgetMaterialSlots(material);
	ForgetMaterialSRBs(material);
	ForgetAtlasLookups(material);
	ForgetMaterialTextures(material);
}

// [Doruk-Aksoy] A slot for a key the table lacks: a new one while there is room, else one that gives way, else 0 (white), for this frame while the table is sealed and for the level when none may give way.
static int NewMaterialSlot(const void *material, int translation, bool pin)
{
	if (g_matSlotTable.Size() < MaterialSlotCapacity()) return PushMaterialSlot(material, translation, pin);
	if (SlotsSealed()) return 0;
	const int victim = MaterialSlotCapacity() > 0 ? RecycleVictim() : -1;
	if (victim > 0) return RecycleSlot(victim, material, translation, pin);
	// Loud, once: a level past the slot count draws its extra materials white, and white walls
	// with no message is the kind of thing that gets diagnosed as a texture-loading fault.
	if (!g_matSlotOverflowSeen)
		Printf("Diligent bindless: more than %u materials in use at once on this level -- falling back to a binding per material"
			"\n", MaterialSlotCapacity());
	g_matSlotOverflowSeen = true;
	return 0;
}

// [rc4l] The engine's animations as plain records and the one each texture index belongs to, rebuilt when ANIMDEFS or the texture list changes size.
static std::vector<zx::hwrender::AnimationDef> g_anims;
static std::vector<int> g_animOfTex;

int AnimationOf(const void *material)
{
	zx::materials::MaterialInfo info;
	if (!zx::materials::DescribeMaterial(material, info)) return -1;
	const TArray<FAnimDef *> &defs = TexMan.GetAnimations();
	if (g_anims.size() != defs.Size() || g_animOfTex.size() != (size_t)TexMan.NumTextures())
	{
		g_anims.clear();
		for (unsigned i = 0; i < defs.Size(); i++)
		{
			zx::hwrender::AnimationDef a;
			a.basePic = defs[i]->BasePic.GetIndex();
			a.numFrames = defs[i]->NumFrames;
			a.discrete = defs[i]->bDiscrete;
			if (a.discrete)
				for (int f = 0; f < defs[i]->NumFrames; f++) a.pics.push_back(defs[i]->Frames[f].FramePic.GetIndex());
			g_anims.push_back(a);
		}
		g_animOfTex = zx::hwrender::ComputeAnimationOfTexture(TexMan.NumTextures(), g_anims);
	}
	const int id = info.textureIndex;
	return (id >= 0 && id < (int)g_animOfTex.size()) ? g_animOfTex[id] : -1;
}

// [Doruk-Aksoy] A baked piece's slot pinned, with every ANIMDEFS frame SlotRemap may show in its place, given a slot when missing.
// [rc4l] Every frame of an animated texture gets a slot, so SlotRemap can point at any frame without a new binding.
static void PinWithFrames(int slot, const void *material, int translation)
{
	g_slotState[slot].pinned = true;
	if (g_slotState[slot].animated) return;
	const int anim = AnimationOf(material);
	if (anim < 0) return;
	g_slotState[slot].animated = true;
	for (const int frame : zx::hwrender::ComputeAnimationFrames(g_anims[anim]))
	{
		const void *fm = zx::materials::MaterialForTextureIndex(frame);
		if (fm == NULL) continue;
		int at = MatIndexFind(fm, translation);
		if (at < 0) at = NewMaterialSlot(fm, translation, true);
		if (at > 0) g_slotState[at].pinned = true;
		// [Doruk-Aksoy] SlotRemap shows the frame's slot, so the frame's own layers are the row read there.
		if (at > 0) FillLayerRow(at, fm, true);
	}
}

int MaterialSlotFor(const void *material, int translation, bool inMesh)
{
	if (g_matSlotTable.Size() == 0) ResetMaterialSlots();
	translation = SlotKey(translation);
	int slot = MatIndexFind(material, translation);
	if (slot < 0) slot = NewMaterialSlot(material, translation, inMesh);
	else if (!inMesh) g_slotState[slot].reserved = g_reserveSerial;
	SeenOf(slot, material, translation);
	// [Doruk-Aksoy] Only a baked key's ANIMDEFS frames take slots, since a dynamic piece is given the frame it shows and never reads SlotRemap.
	if (slot > 0 && inMesh) PinWithFrames(slot, material, translation);
	return slot;
}

// [Doruk-Aksoy] Each layer's slot, made when missing and, for a dynamic piece's, stamped for the working set; 0 where there is no layer.
static void LayerSlots(const void *(&layers)[zx::hwrender::kLayerRowEntries], bool inMesh, int (&slots)[zx::hwrender::kLayerRowEntries])
{
	for (int k = 0; k < zx::hwrender::kLayerRowEntries; k++)
	{
		slots[k] = 0;
		if (layers[k] == NULL) continue;
		slots[k] = MaterialSlotFor(layers[k], 0, inMesh);
		if (!inMesh) NoteDynamicSlotUse(slots[k], layers[k], 0);
	}
}

void FillLayerRow(int slot, const void *material, bool inMesh)
{
	if (slot <= 0 || slot >= (int)zx::hwrender::kMaxMaterialSlots || MaterialSlotCapacity() == 0) return;
	const void *layers[zx::hwrender::kLayerRowEntries];
	if (!GldefsLayers(material, layers)) return;
	int slots[zx::hwrender::kLayerRowEntries];
	LayerSlots(layers, inMesh, slots);
	WriteLayerRow(slot, slots, zx::materials::MaterialSpecularWord(material));
}

void FillActorLayerRow(int actorMaterial)
{
	if (actorMaterial < 0 || actorMaterial >= zx::hwrender::kActorLayerRows || MaterialSlotCapacity() == 0) return;
	const void *layers[zx::hwrender::kLayerRowEntries] = {};
	const void *actor[zx::hwrender::kLayerRowEntries - zx::hwrender::kLayerRowCustom];
	zx::hwrender::ComputeOverlayActorLayers(layers, actor, ActorLayers(actorMaterial, actor));
	int slots[zx::hwrender::kLayerRowEntries];
	LayerSlots(layers, false, slots);
	WriteLayerRow(zx::hwrender::ComputeActorLayerRow(actorMaterial), slots, 0u);
}

int FindReservedSlot(const void *material, int translation)
{
	const int slot = MatIndexFind(material, SlotKey(translation));
	if (slot > 0) g_slotState[slot].reserved = g_reserveSerial;
	return slot;
}

bool KeepReservedSlot(int slot, const void *material, int translation)
{
	if (slot <= 0 || MatIndexFind(material, SlotKey(translation)) != slot) return false;
	g_slotState[slot].reserved = g_reserveSerial;
	return true;
}

void BeginSlotReservation() { g_reserveSerial++; }
void OpenMaterialSlots() { g_sealedFrame = ~0ull; }
void SealMaterialSlots() { g_sealedFrame = FrameBeingBuilt(); }

void UnpinMaterialSlots()
{
	for (size_t i = 1; i < g_slotState.size(); i++) g_slotState[i].pinned = g_slotState[i].animated = false;
	g_recycleOrderFor = 0;
}

int MaterialSlotCount() { return (int)g_matSlotTable.Size(); }
// Force the array to be built again, for telling a stale fill from a wrong index.
void DirtyMaterialSlots() { g_matSlotsDirty = true; }
void ForceMaterialRefill() { g_forceFill = true; g_matSlotsDirty = true; }
void NoteMaterialChanged(const void *material)
{
	for (unsigned i = 0; i < g_matSlotTable.Size(); i++)
		if (g_matSlotTable[i].material == material) NoteSlotChanged((int)i);
}

// [rc4l] ONE binding per pipeline, which is the whole point.
//
// A STATIC shader variable is copied into every SRB made from the pipeline, and this backend makes
// one SRB per (pipeline, material) -- so a 256-slot array bound the old way would cost 256 times the
// material count in descriptors and take the device down. Bindless replaces those bindings rather
// than joining them: with the array in place there is nothing left that varies per material, so
// one binding per world pipeline serves the whole world. See docs/bindless-attempt-notes.md.
static Diligent::IShaderResourceBinding *g_worldSRBs[kWorldPipelines] = { 0 };
// [Doruk-Aksoy] Resources written since the last world commit, each made ready to read before the next one, since that commit checks nothing.
static std::vector<const void *> g_writtenSeen;
static std::vector<Diligent::RefCntAutoPtr<Diligent::IBuffer>> g_writtenBuffers;
static std::vector<Diligent::RefCntAutoPtr<Diligent::ITexture>> g_writtenTextures;
// [Doruk-Aksoy] The world bindings whose resources were checked since they were last filled.
static std::vector<const void *> g_worldChecked;
static bool g_bindlessReady = false;

// [Doruk-Aksoy] One fill's bindings, a pointer per world pipeline, a shared one holding a reference of its own.
// [Doruk-Aksoy] And the table generation it was filled at.
struct WorldBindings { Diligent::IShaderResourceBinding *srbs[kWorldPipelines]; uint32_t filledGen; };
// [Doruk-Aksoy] The generation the current fill holds, and the live slots that came back white in it.
static uint32_t g_worldFilledGen = 0;
static std::vector<int> g_whiteSlots;
static std::vector<unsigned> g_slotsToWrite;

static void ReleaseBindings(WorldBindings &b)
{
	for (Diligent::IShaderResourceBinding *&srb : b.srbs)
		if (srb) { srb->Release(); srb = NULL; }
}

// [Doruk-Aksoy] Fills a refill replaced, filled again once the GPU has finished with them, since each new one is a descriptor set whose memory NVIDIA's driver keeps once freed.
static zx::hwrender::RetiredBindings<WorldBindings> g_retiredWorld;
static const size_t kRetiredWorldKept = 4;
// [Doruk-Aksoy] A fill is kept while it holds the table's generation, which only a change to what a slot holds moves, so a scene rebuild asking for the same table (dbab04 rebuilds about two hundred times a minute) refills nothing.

// What the scene pixel shader said it declares, recorded at creation so the question can be asked
// later -- pipeline setup happens before anything is listening on the console.
static FString g_scenePSResources;

void ReleaseWorldSRBs()
{
	for (int i = 0; i < kWorldPipelines; i++)
		if (g_worldSRBs[i]) { g_worldSRBs[i]->Release(); g_worldSRBs[i] = NULL; }
	g_worldChecked.clear();
	// [Doruk-Aksoy] The retired fills go too, as they were made from the same pipelines.
	WorldBindings retired = {};
	while (zx::hwrender::ComputeTakeRetiredBindings(g_retiredWorld, ~Diligent::Uint64{ 0 }, retired)) ReleaseBindings(retired);
}

// [Doruk-Aksoy] The current fill moved to the retired ones, last drawn in the frame being built; past kRetiredWorldKept the oldest is let go.
static void RetireWorldSRBs()
{
	WorldBindings current = {};
	current.filledGen = g_worldFilledGen;
	bool any = false;
	for (int i = 0; i < kWorldPipelines; i++)
	{
		current.srbs[i] = g_worldSRBs[i];
		any = any || current.srbs[i] != NULL;
		g_worldSRBs[i] = NULL;
	}
	WorldBindings dropped = {};
	if (any && zx::hwrender::ComputeRetireBindings(g_retiredWorld, FrameBeingBuilt(), current, kRetiredWorldKept, dropped)) ReleaseBindings(dropped);
}

// [rc4l] Fill the material array on a BINDING.
//
// Every element, always: an unassigned element is not "mostly bound", and the white placeholder
// covers the slots past the live ones as well as anything whose own upload failed.
// [Doruk-Aksoy] `flags` lets a retired fill's array be written again, and only the slots changed since its `filledGen` are, unless it is `fresh`.
static bool FillMaterialArraySRB(Diligent::IShaderResourceBinding *srb, Diligent::SET_SHADER_RESOURCE_FLAGS flags, bool fresh, uint32_t filledGen)
{
	if (!srb) return false;
	auto *v = srb->GetVariableByName(Diligent::SHADER_TYPE_PIXEL, "uMaterials");
	Diligent::IDeviceObject *white = GetMaterialSRV(NULL, 0);
	if (v == NULL || white == NULL)
	{
		static bool said = false;
		if (!said)
		{
			said = true;
			Printf("Diligent bindless: %s; the shader declared:%s" "\n",
				v ? "no white placeholder texture" : "uMaterials is not on the binding",
				g_scenePSResources.GetChars());
		}
		return false;
	}
	g_stats.matSlotsWhite = 0;
	zx::hwrender::ComputeSlotsToWrite(g_slotChanged, filledGen, fresh, MaterialSlotCapacity(), g_slotsToWrite);
	for (const unsigned i : g_slotsToWrite)
	{
		Diligent::IDeviceObject *obj = NULL;
		if (i < g_matSlotTable.Size())
			obj = MaterialSlotSRV(g_matSlotTable[i]);
		const bool live = (i < g_matSlotTable.Size()) && g_matSlotTable[i].material != NULL;
		if (obj == NULL) obj = white;
		// [rc4l] A slot that came back WHITE for a real material is not filled, it is wrong.
		//
		// GetMaterialSRV falls back to white when it cannot produce a texture yet -- a sprite whose
		// image has not been uploaded on the frame the array happens to be built. Filled once and
		// cached, that fallback is permanent, so a white answer for a live material asks for the
		// array to be built again, with a bound on the retries.
		// [Doruk-Aksoy] A camera texture no view has drawn yet is white too, but its first drawing changes its slot (NoteMaterialChanged), so asking again only refilled the whole array for its first 120 frames.
		if (live && obj == white && !zx::materials::MaterialIsCanvas(g_matSlotTable[i].material))
		{
			g_stats.matSlotsWhite++;
			g_whiteSlots.push_back((int)i);
		}
		if (i < 8 && live)
		{
			g_stats.fillNames[i] = zx::materials::MaterialName(g_matSlotTable[i].material);
			g_stats.fillViews[i] = (const void *)obj;
		}
		v->SetArray(&obj, i, 1, flags);
	}
	ZX_COUNT("gpu/slots/written", "writes", (int)g_slotsToWrite.size());
	return true;
}

// Declared here because refreshing the array can require the pipelines to be made again -- see
// the comment inside RefreshBindless for why that is not optional.

void RefreshBindless()
{
	if (zx::levelmesh::LevelGeneration() != g_bindlessGen)
	{
		ReleaseWorldSRBs();
		g_bindlessReady = false;
		return;
	}
	// [rc4l] Animated textures move through SlotRemap, since Diligent ignores a second write to a bound mutable descriptor and rewriting one the GPU still reads is undefined.
	// [Doruk-Aksoy] Whether or not the last fill is ready, since a recycle may have moved a frame's slot; only a baked animated base is followed.
	if (g_slotRemapBuf)
	{
		const bool moved = zx::hwrender::ComputeSlotRemap(g_matSlotTable.Size(), [](unsigned i) -> int {
			if (!g_slotState[i].animated) return -1;
			const MatSlot &e = g_matSlotTable[i];
			const void *now = zx::materials::MaterialCurrentFrame(e.material);
			return (now == NULL || now == e.material) ? -1 : MatIndexFind(now, e.translation);
		}, g_slotRemap);
		auto *ctx = GetContext();
		if (moved && ctx)
		{
			SendToBuffer(ctx, g_slotRemapBuf, 0, (Diligent::Uint64)g_slotRemap.size() * sizeof(unsigned), &g_slotRemap[0]);
			g_stats.remapUploads++;
		}
		// [Doruk-Aksoy] The layer rows changed since the last upload, in one span after the remap entries.
		if (ctx && g_layerDirtyLo < g_layerDirtyHi)
		{
			SendToBuffer(ctx, g_slotRemapBuf, (Diligent::Uint64)(zx::hwrender::ComputeLayerRowWord(0) + g_layerDirtyLo) * sizeof(unsigned),
				(Diligent::Uint64)(g_layerDirtyHi - g_layerDirtyLo) * sizeof(unsigned), &g_layerRows[g_layerDirtyLo]);
			g_layerDirtyLo = ~0u;
			g_layerDirtyHi = 0;
		}
	}
	if (!g_matSlotsDirty) return;
	g_matSlotsDirty = false;
	// A table that has not changed needs no new bindings -- see g_worldFilledGen.
	if (g_bindlessReady && g_worldFilledGen == g_slotGen && !g_forceFill) return;
	ZX_ZONE("draw/bindless_refill");
	g_bindlessReady = false;
	g_whiteSlots.clear();
	// [Doruk-Aksoy] The fill being replaced waits for the GPU to finish with it, and a retired one it has finished with is filled again rather than new bindings made.
	RetireWorldSRBs();
	WorldBindings reused = {};
	zx::hwrender::ComputeTakeRetiredBindings(g_retiredWorld, FrameFinishedOnGpu(), reused);
	// [rc4l] '-' for a pipeline the fill has not reached.
	memset(g_stats.fillState, '-', kWorldPipelines);
	for (int i = 0; i < kWorldPipelines; i++)
	{
		if (!g_pso.world[i]) { ReleaseBindings(reused); return; }
		// [Doruk-Aksoy] A pipeline taking the same resources as an earlier one commits that one's binding, so a fill makes 2 material arrays rather than 22.
		const int shared = zx::hwrender::ComputeSharedWorldBinding(i, [i](int earlier) { return g_pso.world[i]->IsCompatibleWith(g_pso.world[earlier]); });
		if (shared >= 0 && g_worldSRBs[shared])
		{
			g_worldSRBs[i] = g_worldSRBs[shared];
			g_worldSRBs[i]->AddRef();
			g_stats.fillState[i] = 's';
			continue;
		}
		Diligent::SET_SHADER_RESOURCE_FLAGS flags = Diligent::SET_SHADER_RESOURCE_FLAG_NONE;
		bool fresh = true;
		if (reused.srbs[i])
		{
			fresh = g_forceFill;
			g_worldSRBs[i] = reused.srbs[i];
			reused.srbs[i] = NULL;
			flags = Diligent::SET_SHADER_RESOURCE_FLAG_ALLOW_OVERWRITE;
			g_stats.fillState[i] = 'r';
		}
		else
		{
			g_pso.world[i]->CreateShaderResourceBinding(&g_worldSRBs[i], true);
			if (!g_worldSRBs[i]) { ReleaseBindings(reused); ReleaseWorldSRBs(); return; }
			BindLevelBuffers(g_worldSRBs[i]);
			g_stats.fillState[i] = 'b';
		}
		// uTex and uBrightmap are still declared and still mutable. The shader does not read them
		// while the array is live, but an unassigned sampler is undefined rather than unused.
		Diligent::IDeviceObject *white = GetMaterialSRV(NULL, 0);
		if (auto *v = g_worldSRBs[i]->GetVariableByName(Diligent::SHADER_TYPE_PIXEL, "uTex"))
			v->Set(white, flags);
		if (auto *v = g_worldSRBs[i]->GetVariableByName(Diligent::SHADER_TYPE_PIXEL, "uBrightmap"))
		{
			Diligent::IDeviceObject *bm = GetBrightmapSRV(NULL);
			v->Set(bm ? bm : white, flags);
		}
		if (!FillMaterialArraySRB(g_worldSRBs[i], flags, fresh, reused.filledGen))
		{
			ReleaseBindings(reused);
			ReleaseWorldSRBs();
			static bool said = false;
			if (!said) { said = true; Printf("Diligent bindless: staying on per-material bindings" "\n"); }
			return;
		}
	}
	// [Doruk-Aksoy] What a filled-again fill still holds: its shared pipelines' references.
	ReleaseBindings(reused);
	g_bindlessReady = true;
	// [Doruk-Aksoy] Each binding's next commit checks every resource, the new slots' textures among them.
	g_worldChecked.clear();
	g_stats.fillCount++;
	g_worldFilledGen = g_slotGen;
	g_forceFill = false;
	// [Doruk-Aksoy] A live slot that came back white is written again at the next fill, up to its own bound, reset when its key changes.
	std::sort(g_whiteSlots.begin(), g_whiteSlots.end());
	g_whiteSlots.erase(std::unique(g_whiteSlots.begin(), g_whiteSlots.end()), g_whiteSlots.end());
	bool again = false;
	for (const int slot : g_whiteSlots)
		if (zx::hwrender::ComputeRetryWhite(g_slotState[slot].whiteTries, kWhiteTries)) { g_slotChanged[slot] = g_slotGen + 1; again = true; }
	if (again) { g_slotGen++; g_matSlotsDirty = true; }
	static bool announced = false;
	if (!announced)
	{
		announced = true;
		zx::hwrender::DgReport("Diligent bindless: %d materials in %d slots, %d bindings for the whole world" "\n",
			MaterialSlotCount(), (int)MaterialSlotCapacity(), (int)kWorldPipelines);
	}
}

// [rc4l] A level with more materials than slots gives the whole thing up, rather than drawing the
// extras white.
//
// The overflow path has to be the SAFE one, because it is the one nobody tests: a map big enough to
// reach it is by definition a map that was not to hand. Falling back to per-material bindings costs
// a little submit time on one level; drawing white walls costs a bug report that looks like a
// texture-loading fault.
// See the CCMD: drop everything keyed on an FMaterial address and let it all be made again.
void FlushTextureCache()
{
	ZX_SEAM_UNTIMED("render/flush_textures", Main);   // [Doruk-Aksoy] features/handoff: a frame may be drawing with what this frees
	// [rc4l] The engine's pixels changed (hqresize, hires), so the atlas's copies of them go too.
	ResetAtlas();
	ReleaseBatchSRBs();
	ReleaseMaterialSRBs();
	for (unsigned b = 0; b < g_scene.batches.Size(); b++) g_scene.batches[b].srb = NULL;
	ReleaseWorldSRBs();
	ReleaseMaterials();
	g_bindlessReady = false;
	ForceMaterialRefill();
}

bool BindlessWanted() { return fua_dg_bindless && MaterialSlotCapacity() > 0 && !g_matSlotOverflow; }
bool BindlessActive() { return BindlessWanted() && g_bindlessReady; }
void LatchMaterialSlotOverflow() { g_matSlotOverflow = g_matSlotOverflow || g_matSlotOverflowSeen; }
bool TicSpritesSupported() { return ComputeTicSpritesSupported(BindlessActive(), DeviceTraits().bindsEachMaterial); }


static_assert(zx::hwrender::kBindVertexBuffer == Diligent::BIND_VERTEX_BUFFER && zx::hwrender::kBindIndexBuffer == Diligent::BIND_INDEX_BUFFER &&
	zx::hwrender::kBindUniformBuffer == Diligent::BIND_UNIFORM_BUFFER && zx::hwrender::kBindShaderResource == Diligent::BIND_SHADER_RESOURCE &&
	zx::hwrender::kBindUnorderedAccess == Diligent::BIND_UNORDERED_ACCESS && zx::hwrender::kBindIndirectDrawArgs == Diligent::BIND_INDIRECT_DRAW_ARGS &&
	zx::hwrender::kBindRayTracing == Diligent::BIND_RAY_TRACING, "resourcestate_compute's bind flags are Diligent's");
static_assert(zx::hwrender::kStateVertexBuffer == Diligent::RESOURCE_STATE_VERTEX_BUFFER && zx::hwrender::kStateIndexBuffer == Diligent::RESOURCE_STATE_INDEX_BUFFER &&
	zx::hwrender::kStateConstantBuffer == Diligent::RESOURCE_STATE_CONSTANT_BUFFER && zx::hwrender::kStateShaderResource == Diligent::RESOURCE_STATE_SHADER_RESOURCE &&
	zx::hwrender::kStateIndirectArgument == Diligent::RESOURCE_STATE_INDIRECT_ARGUMENT, "resourcestate_compute's states are Diligent's");


// [rc4l] Whether writes are tracked, letting go of anything held once they are not, since no world commit will.
static bool WritesTracked()
{
	if (zx::hwrender::ComputeTracksWrites(MaterialSlotCapacity())) return true;
	g_writtenSeen.clear();
	g_writtenBuffers.clear();
	g_writtenTextures.clear();
	return false;
}

void NoteBufferWritten(Diligent::IBuffer *buffer)
{
	if (buffer == NULL || !WritesTracked() || zx::hwrender::ComputeBufferReadState(buffer->GetDesc().BindFlags) == 0) return;
	if (zx::hwrender::ComputeNoteOnce(g_writtenSeen, buffer)) g_writtenBuffers.emplace_back(buffer);
}

void NoteTextureWritten(Diligent::ITexture *texture)
{
	if (texture != NULL && WritesTracked() && zx::hwrender::ComputeNoteOnce(g_writtenSeen, texture)) g_writtenTextures.emplace_back(texture);
}

static void ReadyWrittenResources(Diligent::IDeviceContext *ctx)
{
	if (g_writtenSeen.empty()) return;
	std::vector<Diligent::StateTransitionDesc> barriers;
	for (auto &b : g_writtenBuffers)
		barriers.emplace_back(b.RawPtr(), Diligent::RESOURCE_STATE_UNKNOWN,
			(Diligent::RESOURCE_STATE)zx::hwrender::ComputeBufferReadState(b->GetDesc().BindFlags), Diligent::STATE_TRANSITION_FLAG_UPDATE_STATE);
	for (auto &t : g_writtenTextures)
		barriers.emplace_back(t.RawPtr(), Diligent::RESOURCE_STATE_UNKNOWN, Diligent::RESOURCE_STATE_SHADER_RESOURCE, Diligent::STATE_TRANSITION_FLAG_UPDATE_STATE);
	ctx->TransitionResourceStates((Diligent::Uint32)barriers.size(), barriers.data());
	g_writtenSeen.clear();
	g_writtenBuffers.clear();
	g_writtenTextures.clear();
}

static bool IsWorldSRB(const Diligent::IShaderResourceBinding *srb)
{
	for (int i = 0; i < kWorldPipelines; i++)
		if (g_worldSRBs[i] == srb) return true;
	return false;
}

// [rc4l] Commit srb inside one draw loop, checking its resources' states only the first time the loop commits it.
// [Doruk-Aksoy] A world binding is checked only on its first commit since its fill, what was written since made ready before it is committed.
void CommitInLoop(Diligent::IDeviceContext *ctx, zx::hwrender::LoopCommits &loop, Diligent::IShaderResourceBinding *srb)
{
	const bool world = IsWorldSRB(srb);
	if (world) ReadyWrittenResources(ctx);
	CheckLevelBindings(srb);
	const bool transition = world ? zx::hwrender::ComputeNoteOnce(g_worldChecked, srb)
		: !fua_dg_loopcommits || zx::hwrender::ComputeCommitTransitions(loop, srb);
	ctx->CommitShaderResources(srb, transition ? Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION
		: Diligent::RESOURCE_STATE_TRANSITION_MODE_VERIFY);
	ZX_COUNT("gpu/commits_checked", "commits", transition ? 1 : 0);
}

bool SwitchPipeline(Diligent::IDeviceContext *ctx, Diligent::IPipelineState *&bound, Diligent::IPipelineState *run)
{
	if (run == bound) return false;
	ctx->SetPipelineState(run);
	bound = run;
	ZX_COUNT("gpu/pipeline_switches", "switches", 1);
	return true;
}

// The binding to commit for a draw on this pipeline, or NULL if bindless is not carrying it.
Diligent::IShaderResourceBinding *WorldSRB(Diligent::IPipelineState *pso)
{
	if (!BindlessActive()) return NULL;
	for (int i = 0; i < kWorldPipelines; i++)
		if (g_pso.world[i].RawPtr() == pso) return g_worldSRBs[i];   // [rc4l] sprites and decals are on the array too
	return NULL;
}

// [rc4l] Freeing these means forgetting every RAW copy of them as well.
//
// Each scene batch caches the pointer its material resolved to, once, when the batch list is built
// -- so the batches outlive this call and go on pointing at bindings that have been released.
// Committing one is a use-after-free, and it is reached by resizing or MINIMISING the window: that
// resizes the swapchain, which recreates the scene depth and normal textures, which comes through
// here. The engine died in CommitShaderResources every time, from inside the ordinary opaque loop,
// which reads as a driver fault rather than as our own dangling pointer.
//
// Nulling them is enough because the draw loop re-resolves a batch whose binding has gone.

// [rc4l] How many SRBs are alive, for fua_dg_srbcost -- see the CCMD for why the number matters.
void MaterialSRBCounts(int &cached, int &batch)
{
	cached = (int)g_matSRBs.size();
	batch = (int)g_batchSRBs.Size();
}

int LayerRowCount() { return (int)g_layerRowBufs.size(); }

void ForgetMaterialSRBs(const void *material)
{
	for (auto it = g_matSRBs.begin(); it != g_matSRBs.end();)
		if (it->first.a == material)
		{
			if (it->second) it->second->Release();
			it = g_matSRBs.erase(it);
		}
		else ++it;
	for (unsigned b = 0; b < g_scene.batches.Size(); b++)
		if (g_scene.batches[b].resolved == material) g_scene.batches[b].srb = NULL;
}

void ReleaseMaterialSRBs()
{
	ReleaseAtlasSRBs();
	ForgetBatchSRBs();
	for (auto &e : g_matSRBs)
		if (e.second) e.second->Release();
	g_matSRBs.clear();
	g_layerRowBufs.clear();
}

// [rc4l] Drop the pipelines and everything bound to them, so the next upload rebuilds with current
// settings. SRBs are created from a PSO and cannot outlive it.
static int g_builtCull = -1;
static int g_builtOptimize = -1;   // [Doruk-Aksoy] Whether the pipelines' shaders were compiled with SPIRV-Tools' optimizer (SpirvOptimizeOn)
static Diligent::TEXTURE_FORMAT g_builtSceneFormat = Diligent::TEX_FORMAT_UNKNOWN;   // [Doruk-Aksoy] the scene's format the pipelines draw in
static unsigned g_builtSlots = 0;   // [rc4l] the material array size the pipelines were built for
static bool g_builtArray = false;   // [Doruk-Aksoy] whether the scene shaders were built with the array (BindlessWanted)
static int g_builtPremul = -1;   // [Doruk-Aksoy] fua_dg_premulblend as the sprite translucent pipeline was made
static float g_builtAniso = 0.f;    // [rc4l] the anisotropy the samplers were built with
static int g_builtFilter = -1;

// [Doruk-Aksoy] Each GLDEFS shader's world pipelines, by (pipeline, shader), empty for one that could not be made; and every pair ever asked for, which EnsureScenePipeline makes again with the plain ones.
static UserPipelineTable g_userPSOs;
static std::set<std::pair<int, int>> g_userWanted;
// [Doruk-Aksoy] The sprite and model twins a level's set-up queued, started a few at a time by StepUserPrewarm so the device's pool holds no backlog a draw would wait behind.
static std::deque<std::pair<int, int>> g_userQueued;
// [Doruk-Aksoy] Each over-texture pair asked for and built behind the frames: whether its late shaders are started, their jobs, and whether its sprite and model twins are queued and landed yet.
struct PairBuild
{
	std::vector<int> jobs;
	bool started = false, queued = false, landed = false;
};
static std::map<int, PairBuild> g_pairBuilds;
// [Doruk-Aksoy] Pairs asked for ahead of their first draw, as (texture shader, material shader), taken in within the frame's pair budget.
static std::deque<std::pair<int, int>> g_pairAsks;
// [Doruk-Aksoy] Each class and material an actor took, and those not yet turned into asks, whose sprites' shaders are looked up on the main thread.
static std::set<std::pair<const PClass *, int>> g_classesAsked;
static std::vector<std::pair<const PClass *, int>> g_classAsks;
// [Doruk-Aksoy] Each actor's look over a texture shader with the frame it last drew, kept while a pair it asks for is built.
struct HeldLook
{
	int shader;
	unsigned frame;
};
static std::unordered_map<uint64_t, HeldLook> g_heldLooks;
static unsigned g_heldFrame = 0;

// [Doruk-Aksoy] The level's buffers as they are now, by LevelBuffer, null for one not made yet.
static void CurrentLevelBuffers(Diligent::IDeviceObject *(&views)[zx::hwrender::kLevelBuffers])
{
	Diligent::IBuffer *const bufs[zx::hwrender::kLevelBuffers] = { g_scene.pieceBuf, g_scene.stackVisBuf, g_scene.dynDataBuf, g_scene.modelGeoBuf, g_scene.sectorLightBuf, g_scene.liftBuf };
	for (int b = 0; b < zx::hwrender::kLevelBuffers; b++) views[b] = bufs[b] ? bufs[b]->GetDefaultView(Diligent::BUFFER_VIEW_SHADER_RESOURCE) : NULL;
}

static const Diligent::SHADER_TYPE kLevelBufferStages[] = { Diligent::SHADER_TYPE_VERTEX, Diligent::SHADER_TYPE_PIXEL };

void BindLevelBuffers(Diligent::IShaderResourceBinding *srb, Diligent::SET_SHADER_RESOURCE_FLAGS flags)
{
	if (srb == NULL) return;
	Diligent::IDeviceObject *views[zx::hwrender::kLevelBuffers];
	CurrentLevelBuffers(views);
	for (const Diligent::SHADER_TYPE stage : kLevelBufferStages)
		for (int b = 0; b < zx::hwrender::kLevelBuffers; b++)
			if (views[b] != NULL)
				if (auto *v = srb->GetVariableByName(stage, zx::hwrender::ComputeLevelBufferName(b))) v->Set(views[b], flags);
}

// [Doruk-Aksoy] On, each binding committed has its level buffers compared with the current ones, the stale counted in gpu/stale_level_bindings, for the scenarios that require none.
CVAR(Bool, fua_dg_check_level_bindings, false, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)
static double s_staleLevelBindings = 0.0, s_levelBuffersReplaced = 0.0;
static double StaleLevelBindings() { return s_staleLevelBindings; }
static double LevelBuffersReplacedCount() { return s_levelBuffersReplaced; }
static const bool s_levelBindingsCounted = (
	zx::telemetry::Register(zx::telemetry::CounterSpec{ "gpu/stale_level_bindings", "bindings", zx::telemetry::CounterKind::Gauge, 0 }, StaleLevelBindings),
	zx::telemetry::Register(zx::telemetry::CounterSpec{ "gpu/level_buffers_replaced", "times", zx::telemetry::CounterKind::Gauge, 0 }, LevelBuffersReplacedCount),
	true);

void CheckLevelBindings(Diligent::IShaderResourceBinding *srb)
{
	if (!fua_dg_check_level_bindings || srb == NULL) return;
	Diligent::IDeviceObject *views[zx::hwrender::kLevelBuffers];
	CurrentLevelBuffers(views);
	const void *held[2 * zx::hwrender::kLevelBuffers], *current[2 * zx::hwrender::kLevelBuffers];
	int n = 0;
	for (const Diligent::SHADER_TYPE stage : kLevelBufferStages)
		for (int b = 0; b < zx::hwrender::kLevelBuffers; b++)
			if (auto *v = srb->GetVariableByName(stage, zx::hwrender::ComputeLevelBufferName(b)))
			{
				held[n] = v->Get(0);
				current[n++] = views[b];
			}
	s_staleLevelBindings += zx::hwrender::ComputeStaleLevelBuffers(held, current, n);
}

// [Doruk-Aksoy] The bindings holding the level's buffers besides the materials' own: the world's, the leftover batch list and the mirror's.
static void ReleaseLevelBindingsBesideMaterials()
{
	// [rc4l] The world bindings go first, and forgetting them is a use-after-free.
	ReleaseWorldSRBs();
	g_bindlessReady = false;
	// [Doruk-Aksoy] The array is filled again on the bindings made next, which a kept pipeline no longer asks for itself.
	g_matSlotsDirty = true;
	ReleaseBatchSRBs();
	ReleaseMirrorBinding();
}

void ReleaseLevelBindings()
{
	ReleaseLevelBindingsBesideMaterials();
	ReleaseMaterialSRBs();
	for (unsigned i = 0; i < g_scene.batches.Size(); i++) g_scene.batches[i].srb = NULL;
}

void LevelBuffersReplaced()
{
	s_levelBuffersReplaced += 1.0;
	if (!ChosenDeviceApi()->bindingsReadAtCommit)
	{
		ReleaseLevelBindings();
		return;
	}
	// [Doruk-Aksoy] On OpenGL and Direct3D 11 each material's binding, textures and layer row kept, takes the new buffers in place, since remaking them all stalled each growth (hundreds in Complex Doom); the atlas pages' few go.
	ReleaseLevelBindingsBesideMaterials();
	ReleaseAtlasSRBs();
	for (const auto &e : g_matSRBs) BindLevelBuffers(e.second, Diligent::SET_SHADER_RESOURCE_FLAG_ALLOW_OVERWRITE);
}

void ReleaseLevelViews()
{
	ReleaseLevelBindings();
	ReleasePlaneMirrorTargets();
	ReleaseStackPortalTargets();
	ReleaseDecalBindings();
	ReleaseSkyLevel();
	ReleaseTracedMirrorPipeline();
}

void ReleaseScenePipelines()
{
	// [rc4l] A shader resource binding is created FROM a pipeline and does not outlive it, so the level's bindings go first; releasing pipelines under them crashed in CommitShaderResources.
	ReleaseLevelViews();
	ReleasePlaneMirrors();
	ReleaseLineMirrorPipeline();
	ReleaseStackPortals();
	// [rc4l] Their samplers come from the engine's filter too, so they are made again with the rest.
	ReleaseHorizonPipeline();
	ReleaseDecalPipelines();
	ReleaseSkyPipelines();
	g_userPSOs.made.clear();
	// [Doruk-Aksoy] A pair's late shaders go with the shader cache after these, so its build starts again from its programs.
	g_pairBuilds.clear();
	// [Doruk-Aksoy] And every class's material asked for again, whose pairs went with them.
	g_pairAsks.clear();
	g_classAsks.assign(g_classesAsked.begin(), g_classesAsked.end());
	// [Doruk-Aksoy] And the looks kept while pairs built, which may name a pair whose twins just went.
	g_heldLooks.clear();
	for (auto &p : g_pso.world) p.Release();
}

int UserPipelineStatus(Diligent::RefCntAutoPtr<Diligent::IPipelineState> &pso, bool wait)
{
	const Diligent::PIPELINE_STATE_STATUS s = pso->GetStatus(wait);
	if (s == Diligent::PIPELINE_STATE_STATUS_READY) return kUserPipelineReady;
	return s == Diligent::PIPELINE_STATE_STATUS_COMPILING ? kUserPipelineCompiling : kUserPipelineFailed;
}

// [rc4l] Sample textures the way the engine's own renderer is configured to, not the way that looks
// best in isolation.
//
// This used to be hard-wired trilinear-with-point-mag, under a comment claiming that was "the same
// shape the GL renderer uses". It is not: r_texture_filter defaults to 0, which is GL_NEAREST with
// mipmapping off -- Doom's crunchy look. Filtering the Vulkan view instead put a difference on every
// texture detail edge in the frame, which is diffuse rather than localised and therefore reads as
// noise rather than a bug. It dominated the GL-vs-Vulkan measurement and hid whatever real feature
// gaps sit underneath it.
//
// The five modes below are TexFilter[] in gl_texture.cpp, entry for entry. Modes 0 and 2 have
// mipmapping off, which a sampler expresses by refusing to sample past mip 0.
void FillSamplerFromEngine(Diligent::SamplerDesc &samp)
{
	const zx::hwrender::TextureFilter f = zx::hwrender::ComputeTextureFilter((int)r_texture_filter);
	samp.MinFilter = f.minLinear ? Diligent::FILTER_TYPE_LINEAR : Diligent::FILTER_TYPE_POINT;
	samp.MagFilter = f.magLinear ? Diligent::FILTER_TYPE_LINEAR : Diligent::FILTER_TYPE_POINT;
	samp.MipFilter = f.mipLinear ? Diligent::FILTER_TYPE_LINEAR : Diligent::FILTER_TYPE_POINT;
	samp.MaxLOD = f.mipmapped ? 1000.0f : 0.0f;
	// [rc4l] r_texture_filter_anisotropic, as GL's samplers take it.
	const unsigned aniso = zx::hwrender::ComputeAnisotropy(f, r_texture_filter_anisotropic);
	if (aniso > 0)
	{
		samp.MinFilter = samp.MagFilter = samp.MipFilter = Diligent::FILTER_TYPE_ANISOTROPIC;
		samp.MaxAnisotropy = aniso;
	}
}

// [Doruk-Aksoy] A GLDEFS shader's source as its program takes it, read once per key, how its program is put together around it, and whether its program could not be made, which is noted once.
struct UserShaderSource
{
	zx::hwshaders::UserShaderKey key;
	std::string adapted;
	zx::hwshaders::ProgramSpec spec;
	bool broken = false;
	bool made = false;
	std::string name;
	// [Doruk-Aksoy] Raised each time the source is read again, so a pipeline kept from before is made again (ComputeUserPipeline).
	unsigned version = 0;
	// [Doruk-Aksoy] For an over-texture fua_Material's pair, the texture shader it runs over: its key, and its source and entry as the program takes them.
	zx::hwshaders::UserShaderKey baseKey;
	zx::hwshaders::ProgramBase base;
};
static std::vector<UserShaderSource> g_userSources;
static unsigned g_userSourceReads = 0;

// [Doruk-Aksoy] Leave a shader out for good, with the console note GL prints for one of its own.
// [Doruk-Aksoy] A pair's note names both shaders, its actors drawing the material alone (DrawnUserShader).
static void BreakUserShader(UserShaderSource &s, const char *why)
{
	if (s.broken) return;
	s.broken = true;
	if (s.key.baseShader >= 0)
		Printf("%s", zx::hwshaders::ComputeCompoundSkipNote("vulkan", zx::hwshaders::ComputeUserShaderName(s.key), zx::hwshaders::ComputeUserShaderName(s.baseKey), why).c_str());
	else
		Printf("%s", zx::hwshaders::ComputeUserShaderSkipNote("vulkan", s.name, why).c_str());
}

// [Doruk-Aksoy] A shader's source adapted with kProgramNameIndex, and its entry and light hook, from its lump or, for a built-in one, UZDoom's default material; false where there is none.
static bool AdaptSource(const zx::hwshaders::UserShaderKey &key, std::string &adapted, zx::hwshaders::ProgramSpec &spec)
{
	// [Doruk-Aksoy] A built-in shader, for a texture whose Material maps have no fitting shader, has no lump and adapts UZDoom's default material.
	std::string source = zx::hwshaders::ComputeBuiltinMaterialSource(key.type);
	if (!key.lump.empty())
	{
		const int num = Wads.CheckNumForFullName(key.lump.c_str());
		if (num < 0) return false;
		FMemLump data = Wads.ReadLump(num);
		source = data.GetString().GetChars();
	}
	const zx::hwshaders::ShaderEntries entries = zx::hwshaders::ComputeAdaptUserShader(source, zx::hwshaders::kProgramNameIndex, adapted);
	spec.entry = zx::hwshaders::ComputeProgramEntry(entries, key.lighting);
	spec.light = zx::hwshaders::ComputeLightHook(entries);
	return true;
}

static UserShaderSource &UserSource(int shader)
{
	if (g_userSources.size() <= (size_t)shader) g_userSources.resize(shader + 1);
	UserShaderSource &s = g_userSources[shader];
	static const zx::hwshaders::UserShaderKey kNone;
	const zx::hwshaders::UserShaderKey *key = zx::hwshaders::UserShaderKeyOf(shader);
	if (key == NULL) key = &kNone;
	if (s.made && zx::hwshaders::ComputeSameUserShader(s.key, *key)) return s;
	s = UserShaderSource();
	s.version = ++g_userSourceReads;
	s.key = *key;
	s.made = key != &kNone;
	s.name = zx::hwshaders::ComputeUserShaderName(s.key);
	if (!s.made || !AdaptSource(s.key, s.adapted, s.spec))
	{
		s.broken = true;
		return s;
	}
	// [Doruk-Aksoy] A pair's base is read as its own shader is, its prefix keeping the two entries apart.
	if (s.key.baseShader >= 0)
	{
		const zx::hwshaders::UserShaderKey *base = zx::hwshaders::UserShaderKeyOf(s.key.baseShader);
		zx::hwshaders::ProgramSpec baseSpec;
		if (base == NULL || !AdaptSource(*base, s.base.adapted, baseSpec))
		{
			s.broken = true;
			return s;
		}
		s.baseKey = *base;
		s.base.entry = baseSpec.entry;
		s.base.index = zx::hwshaders::kProgramNameIndex;
		s.name = s.name + " over " + zx::hwshaders::ComputeUserShaderName(s.baseKey);
	}
	return s;
}

std::string ProgramBlock(zx::hwshaders::ProgramKind kind, int userShader)
{
	if (userShader < 0 || userShader >= zx::hwshaders::UserShaderCount()) return zx::hwshaders::ComputePlainProgramBlock(kind);
	UserShaderSource &s = UserSource(userShader);
	// [Doruk-Aksoy] The spec points at the cached key, so it is set where the key it names stays put.
	s.spec.key = &s.key;
	s.base.key = &s.baseKey;
	return zx::hwshaders::ComputeUserProgramBlock(kind, s.adapted, s.spec, zx::hwshaders::kProgramNameIndex, s.key.baseShader >= 0 ? &s.base : NULL);
}

int DrawnUserShader(int shader)
{
	// [Doruk-Aksoy] A pair that cannot be made draws its material alone, as its note says.
	if (shader >= 0 && shader < zx::hwshaders::UserShaderCount() && UserSource(shader).broken && UserSource(shader).key.baseShader >= 0)
		return zx::hwshaders::ActorMaterialShader(UserSource(shader).key.actorMaterial);
	return shader;
}

bool UserShaderUsable(int shader)
{
	return shader >= 0 && shader < zx::hwshaders::UserShaderCount() && !UserSource(shader).broken;
}

bool KeepUserPipeline(int shader, Diligent::IPipelineState *plain, Diligent::RefCntAutoPtr<Diligent::IPipelineState> &made)
{
	UserShaderSource &src = UserSource(shader);
	if (!made) { BreakUserShader(src, ""); return false; }
	// [Doruk-Aksoy] Its draws commit the plain pipeline's bindings, so it must take the same resources, as a shader declaring its own cannot.
	if (!made->IsCompatibleWith(plain)) { made.Release(); BreakUserShader(src, "its program does not take the plain pipeline's bindings"); return false; }
	return true;
}

unsigned UserShaderVersion(int shader)
{
	return UserSource(shader).version;
}

const char *UserShaderName(int shader)
{
	return UserSource(shader).name.c_str();
}

// [rc4l] `false`, not Diligent::False -- something in the reshaped DXSDK headers defines False as
// a macro, so the qualified name does not survive the preprocessor here.
static const Diligent::LayoutElement kSceneLayout[] = {
	Diligent::LayoutElement{0, 0, 3, Diligent::VT_FLOAT32, false},   // position
	Diligent::LayoutElement{1, 0, 2, Diligent::VT_FLOAT32, false},   // uv
	Diligent::LayoutElement{2, 0, 1, Diligent::VT_FLOAT32, false},   // piece index
};
// [rc4l] The dynamic stream's one attribute, a reference into its words (ComputeSpriteRef, ComputeGeneralRef).
static const Diligent::LayoutElement kDynLayout[] = {
	Diligent::LayoutElement{0, 0, 1, Diligent::VT_UINT32, false},
	// [Doruk-Aksoy] Where vertex ids start at 0 (vertexIdFromZero), the draw's first vertex: FirstInstanceLocation's place in a buffer of 0, 1, 2... (dgdynamic.cpp g_dynFirstVB).
	Diligent::LayoutElement{1, 1, 1, Diligent::VT_UINT32, false, Diligent::INPUT_ELEMENT_FREQUENCY_PER_INSTANCE},
};

static const Diligent::ShaderResourceVariableDesc kSceneVars[] = {
	{ Diligent::SHADER_TYPE_PIXEL, "uTex", Diligent::SHADER_RESOURCE_VARIABLE_TYPE_MUTABLE },
	{ Diligent::SHADER_TYPE_PIXEL, "uBrightmap", Diligent::SHADER_RESOURCE_VARIABLE_TYPE_MUTABLE },
	// [rc4l] The material array is MUTABLE, which is to say it lives on the BINDING.
	//
	// It was static, and static means Diligent stores it on the pipeline and copies it into
	// every binding at the moment that binding is made -- after which it cannot be rewritten.
	// Following a texture to its next animation frame therefore meant making all thirteen
	// pipelines again, shader compiles and all, twenty times a second. That was reported from
	// play as mouse stutter and as a lowering floor that could not decide what texture it was.
	//
	// On the binding, the same update is one SetArray call on the slots that actually changed.
	{ Diligent::SHADER_TYPE_PIXEL, "uMaterials", Diligent::SHADER_RESOURCE_VARIABLE_TYPE_MUTABLE },
};

// [Doruk-Aksoy] The world samplers as the last EnsureScenePipeline made them, so a GLDEFS shader's pipeline made later has the same and shares the plain one's bindings.
static Diligent::SamplerDesc g_sceneSampler;

// [Doruk-Aksoy] The scene fragment stages by kWpStage*, and their names.
static const char *const kStageSources[] = { kScenePSOpaque, kScenePS, kScenePSTrans, kScenePSRedAlpha, kScenePSGBuffer };
static const char *const kStageNames[] = { "fua scene PS opaque", "fua scene PS masked", "fua scene PS translucent", "fua scene PS red alpha", "fua scene PS masked + gbuffer" };

// [rc4l] Every one has its statics bound, sprites' and decals' included: a pipeline created with none bound died on launch with "No resource is assigned to static shader variable 'Constants'".
// [Doruk-Aksoy] Only buffers made once stay static; the level's are on each binding (BindLevelBuffers), so a pipeline outlives the level.
static void BindWorldStatics(Diligent::IPipelineState *pso)
{
	BindSceneConstants(pso);
	BindLightBuffers(pso);
	if (auto *rv = pso->GetStaticVariableByName(Diligent::SHADER_TYPE_VERTEX, "SlotRemap"))
		rv->Set(g_slotRemapBuf->GetDefaultView(Diligent::BUFFER_VIEW_SHADER_RESOURCE));
	if (auto *hv = pso->GetStaticVariableByName(Diligent::SHADER_TYPE_PIXEL, "SkyHoles"))
		hv->Set(g_scene.skyHoleBuf->GetDefaultView(Diligent::BUFFER_VIEW_SHADER_RESOURCE));
}

// [rc4l] A world pipeline over one vertex layout and set of resources, as ComputeWorldPipelineDesc describes it, the blended ones never writing depth.
// [Doruk-Aksoy] Made on the device's pool when fua_dg_async_pipelines is on, so its statics are bound by the caller once it is ready (BindWorldStatics).
// [Doruk-Aksoy] `premul` blends ps's colour as already multiplied by its alpha (kWpBlendPremul), for the premultiplied sprite pipeline.
static void MakeWorldPipeline(int pass, Diligent::IShader *vs, Diligent::IShader *ps, const char *name, Diligent::RefCntAutoPtr<Diligent::IPipelineState> &out, bool premul = false)
{
	const WorldPipelineDesc d = ComputeWorldPipelineDesc(pass);
	const bool gbuffer = d.stage == kWpStageGBuffer;
	const bool blended = d.blend != kWpBlendNone;
	auto *swap = GetSwapChain();
	if (swap == NULL) return;

	Diligent::GraphicsPipelineStateCreateInfo pci;
	pci.PSODesc.Name = name;
	pci.PSODesc.PipelineType = Diligent::PIPELINE_TYPE_GRAPHICS;
	pci.GraphicsPipeline.NumRenderTargets = gbuffer ? 2 : 1;
	pci.GraphicsPipeline.RTVFormats[0] = SceneColorFormat();
	if (gbuffer) pci.GraphicsPipeline.RTVFormats[1] = Diligent::TEX_FORMAT_RGBA8_UNORM;
	pci.GraphicsPipeline.DSVFormat = swap->GetDesc().DepthBufferFormat;
	pci.GraphicsPipeline.PrimitiveTopology = Diligent::PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
	pci.GraphicsPipeline.RasterizerDesc.CullMode = !d.level ? Diligent::CULL_MODE_NONE :
		(fua_dg_cull == 1) ? Diligent::CULL_MODE_BACK :
		(fua_dg_cull == 2) ? Diligent::CULL_MODE_FRONT : Diligent::CULL_MODE_NONE;	pci.GraphicsPipeline.DepthStencilDesc.DepthEnable = true;
	pci.GraphicsPipeline.DepthStencilDesc.DepthWriteEnable = !blended || d.depthWrite;
	if (ComputeWorldPipelineDrawsAtEqual(pass)) pci.GraphicsPipeline.DepthStencilDesc.DepthFunc = Diligent::COMPARISON_FUNC_LESS_EQUAL;
	ClampDepthLikeGL(pci.GraphicsPipeline);
	if (d.depthBias)
	{
		// [rc4l] GL's glPolygonOffset(-1, -128): -1 times the slope and -128 resolvable steps, which on a float buffer scale with the primitive's depth; swapped, a decal seen square on had no slope to lift it and fought its wall.
		pci.GraphicsPipeline.RasterizerDesc.DepthBias = -128;
		pci.GraphicsPipeline.RasterizerDesc.SlopeScaledDepthBias = -1.f;
	}
	if (blended) SetBlendEquation(pci.GraphicsPipeline.BlendDesc.RenderTargets[0], premul ? kWpBlendPremul : d.blend);
	// [rc4l] The level's pipelines read its vertices; the others draw the dynamic stream.
	pci.GraphicsPipeline.InputLayout.LayoutElements = d.level ? kSceneLayout : kDynLayout;
	pci.GraphicsPipeline.InputLayout.NumElements = d.level ? 3 : DeviceTraits().vertexIdFromZero ? 2 : 1;
	pci.PSODesc.ResourceLayout.DefaultVariableType = Diligent::SHADER_RESOURCE_VARIABLE_TYPE_STATIC;
	// [rc4l] Per call, never static: the filter is the engine's at this rebuild, and a static array would keep the first one forever.
	const Diligent::ImmutableSamplerDesc samplers[] = {
		{ Diligent::SHADER_TYPE_PIXEL, "uTex", g_sceneSampler },
		{ Diligent::SHADER_TYPE_PIXEL, "uBrightmap", g_sceneSampler },
		// [rc4l] The material array's sampler, uMaterials_sampler, is immutable as well, or it is a variable nothing binds.
		{ Diligent::SHADER_TYPE_PIXEL, "uMaterials", g_sceneSampler },
	};
	// [rc4l] The material array is the last of each, left out where the shaders have none (FUA_BINDLESS).
	// [Doruk-Aksoy] ...or the scene draws with a binding per material, as ShaderText leaves FUA_BINDLESS out then too.
	const size_t noArray = BindlessWanted() ? 0 : 1;
	std::vector<Diligent::ShaderResourceVariableDesc> vars(kSceneVars, kSceneVars + sizeof(kSceneVars) / sizeof(kSceneVars[0]) - noArray);
	std::vector<Diligent::ImmutableSamplerDesc> samps(samplers, samplers + sizeof(samplers) / sizeof(samplers[0]) - noArray);
	// [Doruk-Aksoy] The level's buffers on the binding, so the next level, or a buffer outgrown mid-level, makes bindings rather than pipelines.
	for (int b = 0; b < zx::hwrender::kLevelBuffers; b++)
		vars.push_back({ Diligent::SHADER_TYPE_VERTEX, zx::hwrender::ComputeLevelBufferName(b), Diligent::SHADER_RESOURCE_VARIABLE_TYPE_MUTABLE });
	// [Doruk-Aksoy] Where GL binds each material's layers and row with it, they live on the binding as uTex does.
	if (LayersBoundWithMaterial())
	{
		vars.push_back({ Diligent::SHADER_TYPE_PIXEL, zx::hwrender::kLayerRowBlock, Diligent::SHADER_RESOURCE_VARIABLE_TYPE_MUTABLE });
		for (const std::string &n : LayerBindingNames())
		{
			vars.push_back({ Diligent::SHADER_TYPE_PIXEL, n.c_str(), Diligent::SHADER_RESOURCE_VARIABLE_TYPE_MUTABLE });
			if (zx::hwrender::ComputeLayerSamplersEach(DeviceTraits())) samps.push_back({ Diligent::SHADER_TYPE_PIXEL, n.c_str(), g_sceneSampler });
		}
	}
	pci.PSODesc.ResourceLayout.Variables = vars.data();
	pci.PSODesc.ResourceLayout.NumVariables = (Diligent::Uint32)vars.size();
	pci.PSODesc.ResourceLayout.ImmutableSamplers = samps.data();
	pci.PSODesc.ResourceLayout.NumImmutableSamplers = (Diligent::Uint32)samps.size();
	pci.pVS = vs;
	pci.pPS = ps;
	if (AsyncPipelines()) pci.Flags |= Diligent::PSO_CREATE_FLAG_ASYNCHRONOUS;
	CreatePipeline(pci, &out);
}

// [Doruk-Aksoy] A GLDEFS shader's world pipeline once ready: its statics bound and kept only if it takes the plain one's bindings.
static bool FinishUserScenePSO(const std::pair<int, int> &key, Diligent::RefCntAutoPtr<Diligent::IPipelineState> &pso)
{
	if (pso) BindWorldStatics(pso);
	return KeepUserPipeline(key.second, g_pso.world[key.first], pso);
}

// [Doruk-Aksoy] Every GLDEFS shader world pipeline started and not yet ready, waited for.
static void LandUserScenePSOs()
{
	ComputeLandAllUserPipelines(g_userPSOs, UserPipelineStatus, FinishUserScenePSO);
}

// [Doruk-Aksoy] GLDEFS shader `userShader`'s twin of world pipeline `pipeline`, started the first time it is asked for, or the plain one while it is made and for good once left out; `wait` waits for it instead.
static Diligent::IPipelineState *UserScenePSO(int pipeline, int userShader, bool wait)
{
	if (pipeline < 0 || pipeline >= kWorldPipelines) return NULL;
	Diligent::IPipelineState *plain = g_pso.world[pipeline];
	userShader = DrawnUserShader(userShader);
	if (plain == NULL || !UserShaderUsable(userShader) || !ComputeWorldPipelineTakesUserShader(pipeline)) return plain;
	const std::pair<int, int> key(pipeline, userShader);
	auto start = [&]() {
		g_userWanted.insert(key);
		Diligent::RefCntAutoPtr<Diligent::IPipelineState> made;
		const WorldPipelineDesc d = ComputeWorldPipelineDesc(pipeline);
		// [Doruk-Aksoy] One vertex shader serves every GLDEFS shader's program, since only its fragment stage differs.
		auto vs = CompileShader(Diligent::SHADER_TYPE_VERTEX, d.level ? "fua scene VS user" : "fua dynamic VS user", d.level ? kSceneVS.c_str() : kDynamicVS.c_str(), userShader);
		FString name;
		name.Format("%s %s", kStageNames[d.stage], UserShaderName(userShader));
		auto ps = CompileShader(Diligent::SHADER_TYPE_PIXEL, name.GetChars(), kStageSources[d.stage], userShader);
		name.Format("%s %s", d.name, UserShaderName(userShader));
		if (vs && ps) MakeWorldPipeline(pipeline, vs, ps, name.GetChars(), made);
		return made;
	};
	Diligent::RefCntAutoPtr<Diligent::IPipelineState> *made = ComputeUserPipeline(g_userPSOs, key, wait, start, UserPipelineStatus, FinishUserScenePSO, UserShaderVersion(userShader));
	return made != NULL ? made->RawPtr() : plain;
}

// [Doruk-Aksoy] A draw waits for a twin still being made rather than drawing the plain one, whose unshaded frame shows.
Diligent::IPipelineState *ScenePSO(int pipeline, int userShader)
{
	return UserScenePSO(pipeline, userShader, true);
}

// [Doruk-Aksoy] Whether shader i is an over-texture fua_Material's pair, made as its actors first draw (CompoundShader), never by GLDEFS.
static bool IsPairShader(int i)
{
	const zx::hwshaders::UserShaderKey *key = zx::hwshaders::UserShaderKeyOf(i);
	return key != NULL && key->baseShader >= 0;
}

// [Doruk-Aksoy] On keeps every pair held, for a test to see what an actor draws while its pair is built.
CVAR(Bool, fua_dg_pair_hold, false, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)

// [Doruk-Aksoy] Pair `shader`'s programs started behind the frames: the dynamic vertex stage, whose text carries its layer row, and each fragment stage its twins draw with.
static void StartPairBuild(int shader)
{
	ZX_ZONE("gpu/pair_start");   // [Doruk-Aksoy] a pair's programs written and handed to the late workers
	PairBuild &b = g_pairBuilds[shader];
	b.started = true;
	b.jobs.push_back(StartLateShader(Diligent::SHADER_TYPE_VERTEX, "fua dynamic VS user", kDynamicVS.c_str(), shader));
	std::set<int> stages;
	for (int p = 0; p < kWorldPipelines; p++)
		if (ComputeDynamicUserPrewarm(p)) stages.insert(ComputeWorldPipelineDesc(p).stage);
	FString name;
	for (const int stage : stages)
	{
		name.Format("%s %s", kStageNames[stage], UserShaderName(shader));
		b.jobs.push_back(StartLateShader(Diligent::SHADER_TYPE_PIXEL, name.GetChars(), kStageSources[stage], shader));
	}
}

// [Doruk-Aksoy] Each class that took a material turned into asks for its sprites' shaders' pairs, then asks made into pairs whose builds are asked for while the frame's budget lasts, as making one writes its text.
template <class MayWork> static void TakePairAsks(MayWork mayWork)
{
	for (const std::pair<const PClass *, int> &taken : g_classAsks)
	{
		std::set<int> bases;
		zx::hwshaders::ClassSpriteShaders(taken.first, bases);
		for (const std::pair<int, int> &ask : zx::hwrender::ComputePairAsks(bases, { zx::hwshaders::ActorMaterialShader(taken.second) })) g_pairAsks.push_back(ask);
	}
	g_classAsks.clear();
	while (!g_pairAsks.empty() && mayWork())
	{
		const int pair = zx::hwshaders::CompoundShader(g_pairAsks.front().first, g_pairAsks.front().second);
		g_pairAsks.pop_front();
		// [Doruk-Aksoy] Asked for as a draw would (UserShaderDrawable), which a material that runs over no texture shader, or a refused pair, is not.
		if (IsPairShader(pair) && UserShaderUsable(pair)) UserShaderDrawable(pair);
	}
}

// [Doruk-Aksoy] Each pair asked for started, and its programs taken in, while the frame's budget lasts, and each whose programs are all in has its twins queued first, for the frames to start and land without a wait.
static void StepPairBuilds()
{
	const auto begun = std::chrono::steady_clock::now();
	const auto mayWork = [&begun]() { return zx::hwrender::ComputeWithinPairBudget(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begun).count()); };
	TakePairAsks(mayWork);
	for (auto &b : g_pairBuilds)
	{
		if (!b.second.started)
		{
			if (mayWork()) StartPairBuild(b.first);
			continue;
		}
		std::vector<std::pair<int, int>> twins;
		for (int p = 0; p < kWorldPipelines; p++)
			if (ComputeDynamicUserPrewarm(p)) twins.emplace_back(p, b.first);
		// [Doruk-Aksoy] Its twins landed here, as no draw waits on a pair that is held, and the queue lands only while it holds more.
		if (b.second.queued && !b.second.landed) b.second.landed = zx::hwrender::ComputeUserPipelinesLanded(g_userPSOs, twins, UserPipelineStatus, FinishUserScenePSO);
		if (b.second.queued || !std::all_of(b.second.jobs.begin(), b.second.jobs.end(), [&](int job) { return LateShaderIn(job, mayWork()); })) continue;
		b.second.queued = true;
		for (const std::pair<int, int> &twin : twins) g_userQueued.push_front(twin);
	}
}

// [Doruk-Aksoy] Whether a queued twin of `shader` may start: any but a pair's, which waits for its programs, its build asked for if it was not.
static bool PairProgramsIn(int shader)
{
	return !IsPairShader(shader) || g_pairBuilds[shader].queued;
}

bool UserShaderDrawable(int shader)
{
	if (!IsPairShader(shader) || !UserShaderUsable(shader)) return true;
	bool in = true;
	for (int p = 0; p < kWorldPipelines; p++)
		if (ComputeDynamicUserPrewarm(p)) in = in && zx::hwrender::ComputeUserPipelineIn(g_userPSOs, std::make_pair(p, shader));
	// [Doruk-Aksoy] Asked for here and started by StepPairBuilds within a frame budget, as a hundred seen at once cost a frame tens of ms.
	if (!in) g_pairBuilds[shader];
	return in && !fua_dg_pair_hold;
}

// [Doruk-Aksoy] Frames a look goes unseen before it is let go of.
static const unsigned kHeldSpan = 1024;

// [Doruk-Aksoy] Shader's fua_Material, -1 for none, and whether it reads its actor's row.
static int ActorMaterialOfShader(int shader, bool &readsRow)
{
	const zx::hwshaders::UserShaderKey *key = zx::hwshaders::UserShaderKeyOf(shader);
	readsRow = key != NULL && std::any_of(key->uniforms.begin(), key->uniforms.end(), [](const zx::hwshaders::ShaderUniform &u) { return u.perActor; });
	return key != NULL ? key->actorMaterial : -1;
}

int HeldUserShader(unsigned int actorId, int textureShader, int wanted)
{
	const bool ready = UserShaderDrawable(wanted);
	const uint64_t key = zx::hwrender::ComputeHeldKey(actorId, textureShader);
	const auto found = g_heldLooks.find(key);
	bool readsRow = false, heldReadsRow = false;
	const int material = ActorMaterialOfShader(wanted, readsRow);
	const int held = found != g_heldLooks.end() ? found->second.shader : zx::hwrender::kNoHeldShader;
	const int heldMaterial = held >= 0 ? ActorMaterialOfShader(held, heldReadsRow) : -1;
	// [Doruk-Aksoy] One first seen while its pair builds draws its texture's own shader, the sprite's look before its material's.
	const int drawn = zx::hwrender::ComputeHeldActorShader(wanted, ready, held, heldMaterial, heldReadsRow, material, textureShader);
	g_heldLooks[key] = HeldLook{ ready ? wanted : held, g_heldFrame };
	return drawn;
}

// [Doruk-Aksoy] An actor's class took a material (SetMaterialTaken), on the main thread: its sprites' pairs asked for before it draws.
static void AskClassPairs(const PClass *cls, int material)
{
	ZX_SEAM_UNTIMED("render/pairasks", Main);   // [Doruk-Aksoy] features/handoff: a tic's take reaches here through RunOrQueue, never from the game thread
	if (g_classesAsked.insert(std::make_pair(cls, material)).second) g_classAsks.emplace_back(cls, material);
}
static const bool s_asksClassPairs = (zx::actormaterials::SetMaterialTaken(&AskClassPairs), true);

// [Doruk-Aksoy] As a map loads, every fua_Prewarm material's pairs with every sprite shader asked for.
static void AskPrewarmedPairs()
{
	std::vector<int> materials;
	for (int m = 0; m < zx::actormaterials::MaterialCount(); m++)
		if (zx::hwshaders::ActorMaterialPrewarmed(m)) materials.push_back(zx::hwshaders::ActorMaterialShader(m));
	for (const std::pair<int, int> &ask : zx::hwrender::ComputePairAsks(zx::hwshaders::SpriteUserShaders(), materials)) g_pairAsks.push_back(ask);
}

// [Doruk-Aksoy] How many pairs of fua_Material `name` are asked for and how many landed, for a test to see pairs built that no frame drew.
DIAG_ONLY_CCMD(fua_dg_pairs)
{
	const int material = argv.argc() > 1 ? zx::actormaterials::MaterialIndex(argv[1]) : -1;
	int asked = 0, landed = 0;
	for (const auto &b : g_pairBuilds)
	{
		const zx::hwshaders::UserShaderKey *key = zx::hwshaders::UserShaderKeyOf(b.first);
		if (key == NULL || key->actorMaterial != material) continue;
		asked++;
		if (b.second.landed) landed++;
	}
	Printf("fua_dg_pairs %s: asked %d, landed %d\n", argv.argc() > 1 ? argv[1] : "", asked, landed);
}

// [Doruk-Aksoy] The frame count moved on, and every so often each look unseen past the span let go of.
static void StepHeldLooks()
{
	if (++g_heldFrame % kHeldSpan != 0) return;
	for (auto it = g_heldLooks.begin(); it != g_heldLooks.end();)
		it = zx::hwrender::ComputeHeldStale(it->second.frame, g_heldFrame, kHeldSpan) ? g_heldLooks.erase(it) : std::next(it);
}

// [Doruk-Aksoy] The GLDEFS programs a launch started, with what each was asked as, kept until every one is in so their note and any left out wait for the last.
static struct
{
	std::vector<ShaderAsk> asks;
	std::vector<Diligent::RefCntAutoPtr<Diligent::IShader>> made;
	size_t firstProgram = 0;
	int count = 0;
	double startedMs = 0;
	int64_t started = 0;
	// [Doruk-Aksoy] By GLDEFS shader, whether all its programs and the shared vertex stages are in.
	std::vector<bool> shadersIn;
	// [Doruk-Aksoy] By ask, whether its compile has started, empty when all have; a launch's helpers start each once its binary is kept.
	std::vector<bool> began;
} g_userPrograms;

// [Doruk-Aksoy] Each started program asked after without a wait, which moves a GL one from its compile on to its link, and the GLDEFS shaders with all theirs in noted; true once none is still compiling.
static bool PollUserPrograms()
{
	std::vector<int> owner;
	std::vector<bool> settled;
	bool all = true;
	for (size_t i = 0; i < g_userPrograms.made.size(); i++)
	{
		const Diligent::RefCntAutoPtr<Diligent::IShader> &s = g_userPrograms.made[i];
		const bool began = i >= g_userPrograms.began.size() || g_userPrograms.began[i];
		const bool in = began && (!s || s->GetStatus(false) != Diligent::SHADER_STATUS_COMPILING);
		owner.push_back(i < g_userPrograms.firstProgram ? -1 : g_userPrograms.asks[i].userShader);
		settled.push_back(in);
		all = all && in;
	}
	g_userPrograms.shadersIn = zx::hwrender::ComputeUserShadersSettled(g_userPrograms.count, owner, settled);
	return all;
}

// [Doruk-Aksoy] Once every started program is in: a GLDEFS shader with a failed one is left out, as GL notes its own, the launch's note is printed and the programs let go of (the shader cache keeps them).
static void FinishUserPrograms()
{
	int leftOut = 0, programs = 0;
	for (int i = 0; i < g_userPrograms.count; i++) leftOut += UserShaderUsable(i) ? 0 : 1;
	for (size_t i = g_userPrograms.firstProgram; i < g_userPrograms.made.size(); i++)
	{
		const Diligent::RefCntAutoPtr<Diligent::IShader> &s = g_userPrograms.made[i];
		const bool ok = s && s->GetStatus(false) == Diligent::SHADER_STATUS_READY;
		programs += ok ? 1 : 0;
		const int shader = g_userPrograms.asks[i].userShader;
		if (!ok && UserShaderUsable(shader)) { BreakUserShader(UserSource(shader), ""); leftOut++; }
	}
	const double ms = g_userPrograms.startedMs + (zx::telemetry::NowNs() - g_userPrograms.started) / 1e6;
	Printf("%s", zx::hwshaders::ComputePrecompileNote(g_userPrograms.count, programs, leftOut, ms).c_str());
	g_userPrograms.asks.clear();
	g_userPrograms.made.clear();
	g_userPrograms.shadersIn.clear();
	g_userPrograms.began.clear();
}

// [Doruk-Aksoy] A launch's programs noted with none started yet, each started once made ahead elsewhere (TakeUserPrograms): by GL's helpers or Direct3D's workers.
static void BeginUserPrograms(const std::vector<ShaderAsk> &asks, size_t firstProgram, int count, double startedMs)
{
	g_userPrograms.asks = asks;
	g_userPrograms.made.assign(asks.size(), Diligent::RefCntAutoPtr<Diligent::IShader>());
	g_userPrograms.began.assign(asks.size(), false);
	g_userPrograms.firstProgram = firstProgram;
	g_userPrograms.count = count;
	g_userPrograms.startedMs = startedMs;
	g_userPrograms.started = zx::telemetry::NowNs();
}

// [Doruk-Aksoy] Up to `most` (all for a negative one) of the launch's asks `ready` marks and not started yet compiled now, in the background where the device can, so no pipeline compiles one on this thread; true once none is left to start.
static bool TakeUserPrograms(const std::vector<bool> &ready, int most)
{
	auto &p = g_userPrograms;
	bool left = false;
	const std::vector<int> todo = zx::hwrender::ComputeAsksToTake(ready, p.began, most, left);
	std::vector<ShaderAsk> asks;
	for (const int i : todo) asks.push_back(p.asks[(size_t)i]);
	const std::vector<Diligent::RefCntAutoPtr<Diligent::IShader>> made = asks.empty() ? std::vector<Diligent::RefCntAutoPtr<Diligent::IShader>>() : CompileShadersAsync(asks);
	for (size_t k = 0; k < todo.size(); k++)
	{
		p.made[(size_t)todo[k]] = made[k];
		p.began[(size_t)todo[k]] = true;
	}
	return !left && std::all_of(p.began.begin(), p.began.end(), [](bool b) { return b; });
}

EXTERN_CVAR(Bool, fua_dg_precompile_async)
// [Doruk-Aksoy] Off links a launch's GLDEFS programs in the engine itself on OpenGL, for timing the helpers against.
CVAR(Bool, fua_dg_gl_helpers, true, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)

// [Doruk-Aksoy] Programs a helper links before it exits, a few seconds' work, so each exit hands its links to the driver's cache early.
static const int kGLProgramsPerHelper = 8;

// [Doruk-Aksoy] A launch's GLDEFS programs being linked by helper processes (ComputeGLWarmInHelpers): their batch file, each program's GLDEFS shader in batch order, the chunks, the helper on each lane and the GLDEFS shaders whose programs all ended.
static struct
{
	std::string batch;
	std::vector<int> owner;
	std::vector<std::pair<int, int>> chunks;
	std::vector<int> state;
	std::vector<bool> wanted;
	std::vector<void *> lanes;
	std::vector<int> laneChunk;
	// [Doruk-Aksoy] By batch program, its index in the launch's asks (g_userPrograms).
	std::vector<int> askOf;
} g_glHelpers;

static bool GLHelpersActive() { return !g_glHelpers.chunks.empty(); }

void ReleaseGLHelpers()
{
	for (void *helper : g_glHelpers.lanes) Fua_LetGoOfHelper(helper);
	Fua_RemoveHelperFile(g_glHelpers.batch);
	g_glHelpers.batch.clear();
	g_glHelpers.owner.clear();
	g_glHelpers.chunks.clear();
	g_glHelpers.state.clear();
	g_glHelpers.wanted.clear();
	g_glHelpers.lanes.clear();
	g_glHelpers.laneChunk.clear();
	g_glHelpers.askOf.clear();
}

// [Doruk-Aksoy] Shader compiles a frame starts behind the helpers, each a few ms of the driver's on this thread.
static const int kGLCompilesPerFrame = 2;

// [Doruk-Aksoy] Each ended helper's chunk marked and let go of, each free lane given the next chunk, and up to `most` of the engine's compiles of ended chunks started (TakeUserPrograms); true once every chunk has ended and every compile started.
static bool StepGLHelpers(int most)
{
	auto &h = g_glHelpers;
	for (size_t l = 0; l < h.lanes.size(); l++)
	{
		int code = 0;
		if (h.lanes[l] != NULL && Fua_HelperEnded(h.lanes[l], code))
		{
			h.state[(size_t)h.laneChunk[l]] = zx::hwrender::kGLWarmEnded;
			Fua_LetGoOfHelper(h.lanes[l]);
			h.lanes[l] = NULL;
		}
		const int next = h.lanes[l] == NULL ? zx::hwrender::ComputeNextGLWarmChunk(h.state, h.wanted) : -1;
		if (next < 0) continue;
		h.lanes[l] = Fua_StartHelper(zx::hwrender::ComputeGLWarmHelperArgs(h.batch, h.chunks[(size_t)next].first, h.chunks[(size_t)next].second));
		h.state[(size_t)next] = h.lanes[l] != NULL ? zx::hwrender::kGLWarmRunning : zx::hwrender::kGLWarmEnded;
		h.laneChunk[l] = next;
	}
	const bool started = TakeUserPrograms(zx::hwrender::ComputeGLWarmAsksReady((int)g_userPrograms.asks.size(), h.askOf, h.chunks, h.state), most);
	return started && zx::hwrender::ComputeGLWarmWantedEnded(h.state, std::vector<bool>(h.state.size(), true));
}

// [Doruk-Aksoy] Where the driver links each GL program only on the thread that asks for it and one process at a time (ComputeGLWarmInHelpers), `asks` without a kept binary handed to helper processes to link and keep, which the engine's own programs then load; false where they are not, none is left to link, or none could start.
static bool StartGLHelpers(const std::vector<ShaderAsk> &asks, size_t firstProgram, int count, double startedMs)
{
	Diligent::IRenderDevice *dev = GetDevice();
	const bool nvidia = dev != NULL && dev->GetAdapterInfo().Vendor == Diligent::ADAPTER_VENDOR_NVIDIA;
	if (!zx::hwrender::ComputeGLWarmInHelpers(DeviceTraits().shaders == zx::hwrender::ShaderText::TranslatedGLSL, nvidia, fua_dg_gl_helpers, fua_dg_precompile_async)) return false;
	const std::vector<std::string> texts = GLDriverTexts(asks);
	std::vector<int> owner;
	for (size_t i = 0; i < asks.size(); i++) owner.push_back(i < firstProgram ? -1 : asks[i].userShader);
	std::vector<zx::hwrender::GLWarmProgram> programs;
	auto &h = g_glHelpers;
	h.owner.clear();
	h.askOf.clear();
	for (const int i : zx::hwrender::ComputeGLWarmOrder(owner))
	{
		// [Doruk-Aksoy] Each binary kept in the record the engine's own link reads (dgdevice_gl.cpp), and one kept already by an earlier launch left out.
		std::string path, key;
		if (texts[(size_t)i].empty() || !GLBinaryRecord((int)asks[(size_t)i].type, texts[(size_t)i], path, key) || FileExists(path.c_str())) continue;
		programs.push_back({ asks[(size_t)i].type == Diligent::SHADER_TYPE_VERTEX, texts[(size_t)i], path, key });
		h.owner.push_back(owner[(size_t)i]);
		h.askOf.push_back(i);
	}
	if (programs.empty()) return false;
	h.batch = Fua_WriteHelperFile(zx::hwrender::ComputeGLWarmBatch(programs));
	if (h.batch.empty()) return false;
	h.chunks = zx::hwrender::ComputeGLWarmChunks((int)programs.size(), kGLProgramsPerHelper);
	const int lanes = zx::hwrender::ComputeGLWarmLanes((int)std::thread::hardware_concurrency(), (int)h.chunks.size());
	h.state.assign(h.chunks.size(), zx::hwrender::kGLWarmQueued);
	h.wanted.assign(h.chunks.size(), false);
	h.lanes.assign((size_t)lanes, NULL);
	h.laneChunk.assign((size_t)lanes, -1);
	// [Doruk-Aksoy] The engine's own compiles of them, each started once its binary is kept.
	BeginUserPrograms(asks, firstProgram, count, startedMs);
	StepGLHelpers(-1);
	// [Doruk-Aksoy] A platform that starts no helper links them all in the engine as before.
	if (std::all_of(h.lanes.begin(), h.lanes.end(), [](void *p) { return p == NULL; }))
	{
		ReleaseGLHelpers();
		return false;
	}
	return true;
}

// [Doruk-Aksoy] The level's GLDEFS shaders' chunks taken first by the helpers and waited for, at most a minute, so the level's links read the driver's cache rather than each being linked here in turn.
static void WaitGLHelpersFor(const std::vector<bool> &wantedShader)
{
	if (!GLHelpersActive()) return;
	ZX_ZONE("load/user_shader_helpers");   // [Doruk-Aksoy] a level start waiting for helpers linking its GLDEFS programs
	auto &h = g_glHelpers;
	h.wanted = zx::hwrender::ComputeGLWarmChunksWanted(h.chunks, h.owner, wantedShader);
	const int64_t until = zx::telemetry::NowNs() + (int64_t)60 * 1000000000;
	while (!StepGLHelpers(-1) && !zx::hwrender::ComputeGLWarmWantedEnded(h.state, h.wanted) && zx::telemetry::NowNs() < until)
		std::this_thread::sleep_for(std::chrono::milliseconds(2));
	if (StepGLHelpers(-1)) ReleaseGLHelpers();
}

// [Doruk-Aksoy] By ask, its Direct3D job (StartHlslJobs) while a launch's workers make them; empty otherwise.
static std::vector<int> g_hlslJobOf;

// [Doruk-Aksoy] Whether each of the launch's asks has its Direct3D job made.
static std::vector<bool> HlslAsksReady()
{
	std::vector<bool> ready;
	for (const int job : g_hlslJobOf) ready.push_back(HlslJobMade(job));
	return ready;
}

// [Doruk-Aksoy] Where shaders are HLSL and made ahead asynchronously, `asks` handed to workers behind the frames (StartHlslJobs) and each taken in once made; false elsewhere.
static bool StartHlslWorkers(const std::vector<ShaderAsk> &asks, size_t firstProgram, int count, double startedMs)
{
	if (DeviceTraits().shaders != zx::hwrender::ShaderText::TranslatedHLSL || !fua_dg_precompile_async) return false;
	g_hlslJobOf = StartHlslJobs(asks);
	BeginUserPrograms(asks, firstProgram, count, startedMs);
	TakeUserPrograms(HlslAsksReady(), -1);
	return true;
}

// [Doruk-Aksoy] Each frame's take of the Direct3D jobs made since, and the workers let go of once all are in.
static void StepHlslWorkers()
{
	if (g_hlslJobOf.empty() || !TakeUserPrograms(HlslAsksReady(), -1)) return;
	g_hlslJobOf.clear();
	ReleaseHlslJobs();
}

// [Doruk-Aksoy] Whether GLDEFS shader `shader`'s programs are in, so a queued pipeline of it starts without waiting on the driver; true once all a launch started are, and for a shader that launch did not start.
static bool UserProgramsIn(int shader)
{
	const std::vector<bool> &in = g_userPrograms.shadersIn;
	return g_userPrograms.made.empty() || shader < 0 || (size_t)shader >= in.size() || in[(size_t)shader];
}

bool UserProgramsInFor(const std::pair<int, int> &key)
{
	return UserProgramsIn(key.second) && PairProgramsIn(key.second);
}

void PrewarmUserPipelines()
{
	const size_t before = g_userPSOs.made.size();
	cycle_t clock;
	clock.Reset();
	clock.Clock();
	// [Doruk-Aksoy] Every one the level's surfaces take started first, so the pool makes them side by side, then those waited for.
	std::set<std::pair<int, int>> asked;
	auto ask = [&](int pipeline, int shader) { UserScenePSO(pipeline, shader, false); asked.emplace(pipeline, shader); };
	std::vector<bool> levelShaders((size_t)zx::hwshaders::UserShaderCount(), false);
	for (unsigned i = 0; i < g_scene.batches.Size(); i++)
		if (g_scene.batches[i].userShader >= 0 && (size_t)g_scene.batches[i].userShader < levelShaders.size()) levelShaders[(size_t)g_scene.batches[i].userShader] = true;
	WaitGLHelpersFor(levelShaders);
	// [Doruk-Aksoy] Direct3D's workers take the level's jobs first, while this thread makes or waits for each as the level's pipelines ask.
	if (!g_hlslJobOf.empty()) WantHlslJobs(levelShaders);
	for (unsigned i = 0; i < g_scene.batches.Size(); i++)
	{
		const SceneBatch &b = g_scene.batches[i];
		if (b.userShader < 0) continue;
		if (b.blend != 0)
		{
			ask(ComputeBatchPipeline(b.blend), b.userShader);
			if (ComputePaintsSolid(b.mirrorSector >= 0, b.blend)) ask(kWpTransSolid, b.userShader);
			continue;
		}
		ask(kWpMasked, b.userShader);
		ask(kWpMaskedGBuffer, b.userShader);
	}
	// [Doruk-Aksoy] Every GLDEFS shader's sprite and model twins too, as a spawned actor's is not known before it draws: queued for the frames to start where that is next to free (QueuePipelines), or made now where it is not.
	g_userQueued.clear();
	for (int s = 0; s < zx::hwshaders::UserShaderCount(); s++)
		for (int p = 0; p < kWorldPipelines; p++)
		{
			if (!ComputeDynamicUserPrewarm(p) || !UserShaderUsable(s)) continue;
			if (QueuePipelines()) g_userQueued.emplace_back(p, s);
			else ask(p, s);
		}
	// [Doruk-Aksoy] Not those the frames' queue has in flight, which the level does not draw with: waiting for them held a level start up to a second.
	zx::hwrender::ComputeLandUserPipelines(g_userPSOs, asked, UserPipelineStatus, FinishUserScenePSO);
	clock.Unclock();
	if (g_userPSOs.made.size() > before || !g_userQueued.empty())
		zx::hwrender::DgReport("vulkan: %d GLDEFS shader pipelines made ahead in %.0f ms, %d queued\n", (int)(g_userPSOs.made.size() - before), clock.TimeMS(), (int)g_userQueued.size());
	AskPrewarmedPairs();
}

// [Doruk-Aksoy] Vulkan shaders whose SPIR-V a frame writes to disk, a few files each so the first launch's frames are not held.
static const int kSpirvKeptPerFrame = 4;

void StepUserPrewarm()
{
	// [Doruk-Aksoy] Made on the pool while frames go on, so none is one a frame waited on.
	NoteMadeAhead(true);
	if (GLHelpersActive() && StepGLHelpers(kGLCompilesPerFrame)) ReleaseGLHelpers();
	StepHlslWorkers();
	KeepSettledSpirv(kSpirvKeptPerFrame);
	if (!g_userPrograms.made.empty() && PollUserPrograms()) FinishUserPrograms();
	StepPairBuilds();
	StepHeldLooks();
	if (!g_userQueued.empty())
		ComputeStepQueuedPipelines(g_userPSOs, g_userQueued, kUserPrewarmInFlight, UserProgramsInFor,
			[](const std::pair<int, int> &key) { UserScenePSO(key.first, key.second, false); }, UserPipelineStatus, FinishUserScenePSO);
	Step2DPrewarm();
	NoteMadeAhead(false);
}

// [Doruk-Aksoy] Off leaves each GLDEFS shader's programs to the frame that first draws with one, as before, for timing a launch against.
CVAR(Bool, fua_dg_precompile_shaders, true, CVAR_ARCHIVE)
// [Doruk-Aksoy] Off compiles them one after another on this thread, for timing the device's pool against.
CVAR(Bool, fua_dg_precompile_async, true, CVAR_ARCHIVE)

// [Doruk-Aksoy] The fragment stages a GLDEFS shader's pieces draw with (ComputeWorldPipelineDesc's, the opaque one never asked for), compiled ahead with the 2D layer's.
static const int kUserStages[] = { kWpStageMasked, kWpStageGBuffer, kWpStageTrans };

// [Doruk-Aksoy] Each fragment program a usable GLDEFS shader is compiled into ahead of its first draw, by name and source, a kind at a time: every 2D one first (a HUD draws in the first frame), then each scene stage, as a driver finishing them behind the frames takes them in that order.
template <class Each> static void ForEachUserProgram(Each each)
{
	FString name;
	for (int i = 0; i < zx::hwshaders::UserShaderCount(); i++)
	{
		// [Doruk-Aksoy] No actor draws in 2D, so a pair has no 2D program.
		if (!UserShaderUsable(i) || IsPairShader(i)) continue;
		name.Format("fua 2D PS %s", UserShaderName(i));
		each(i, name.GetChars(), Ps2DSource());
	}
	for (const int stage : kUserStages)
		for (int i = 0; i < zx::hwshaders::UserShaderCount(); i++)
		{
			if (!UserShaderUsable(i)) continue;
			name.Format("%s %s", kStageNames[stage], UserShaderName(i));
			each(i, name.GetChars(), kStageSources[stage]);
		}
}

void PrecompileUserShaders()
{
	// [Doruk-Aksoy] features/postprocess's programs start at launch with these, each on its own guard.
	PrecompilePostShaders();
	static int doneFor = -1;
	const int count = zx::hwshaders::UserShaderCount();
	// [Doruk-Aksoy] Pairs made since are no new GLDEFS, so they compile nothing again at the next level.
	int declared = 0;
	for (int i = 0; i < count; i++) declared += IsPairShader(i) ? 0 : 1;
	if (!fua_dg_precompile_shaders || GetDevice() == NULL || declared == doneFor) return;
	doneFor = declared;
	if (count == 0) return;
	ZX_ZONE("load/user_shaders");   // [Doruk-Aksoy] every GLDEFS shader's programs compiled at launch
	cycle_t clock;
	clock.Reset();
	clock.Clock();
	// [Doruk-Aksoy] Both vertex stages and every program asked for first, so the pool has them all at once, then all settled side by side.
	std::vector<ShaderAsk> asks = {
		{ Diligent::SHADER_TYPE_VERTEX, "fua scene VS user", kSceneVS.c_str(), 0 },
		{ Diligent::SHADER_TYPE_VERTEX, "fua dynamic VS user", kDynamicVS.c_str(), 0 },
	};
	const size_t firstProgram = asks.size();
	ForEachUserProgram([&](int shader, const char *name, const char *source) { asks.push_back({ Diligent::SHADER_TYPE_PIXEL, name, source, shader }); });
	clock.Unclock();
	if (StartGLHelpers(asks, firstProgram, count, clock.TimeMS()) || StartHlslWorkers(asks, firstProgram, count, clock.TimeMS()))
	{
		Queue2DUserPipelines();
		return;
	}
	clock.Clock();
	std::vector<Diligent::RefCntAutoPtr<Diligent::IShader>> made;
	if (fua_dg_precompile_async) made = CompileShadersAsync(asks);
	else for (const ShaderAsk &a : asks) made.push_back(CompileShader(a.type, a.name.c_str(), a.source, a.userShader));
	clock.Unclock();
	g_userPrograms.asks = asks;
	g_userPrograms.made = made;
	g_userPrograms.firstProgram = firstProgram;
	g_userPrograms.count = count;
	g_userPrograms.startedMs = clock.TimeMS();
	g_userPrograms.started = zx::telemetry::NowNs();
	if (!zx::hwrender::ComputeUserProgramsInBackground(DeviceTraits(), QueuePipelines(), fua_dg_precompile_async))
	{
		std::vector<Diligent::IShader *> pending;
		for (auto &m : made) pending.push_back(m.RawPtr());
		SettleShaders(pending);
	}
	// [Doruk-Aksoy] Settled ones are finished now; any left are asked after each frame (StepUserPrewarm).
	if (PollUserPrograms()) FinishUserPrograms();
	// [Doruk-Aksoy] Their 2D pipelines then, so a HUD graphic's first frame draws shaded.
	Queue2DUserPipelines();
}

// [Doruk-Aksoy] The level-sized buffers the pipelines' shaders read from each binding, made where missing or outgrown; `replaced` says one was made.
static bool EnsureLevelBuffers(FString &err, bool &replaced)
{
	// [rc4l] A level with more sectors than the sector light table holds makes it again.
	if (!g_scene.sectorLightBuf || (unsigned)numsectors > g_scene.sectorLightCapacity)
	{
		const unsigned sectorsHeld = zx::hwrender::ComputeLevelTableCapacity(numsectors);
		g_scene.sectorLightBuf.Release();
		g_scene.sectorLightWords.clear();
		if (!CreateStructuredBuffer("fua sector light", 4, sectorsHeld * zx::levelmesh::kSectorLightWords, NULL, g_scene.sectorLightBuf))
		{ err = "sector light buffer creation failed"; return false; }
		g_scene.sectorLightCapacity = sectorsHeld;
		replaced = true;
	}
	// [Doruk-Aksoy] The lift table at a quarter past the entries taken, which EnsureDynamicRecords grows as more are taken.
	const unsigned lifts = (unsigned)(zx::levelmesh::LevelLifts().values.size() / zx::levelmesh::kLiftFloats);
	if (!g_scene.liftBuf || lifts > g_scene.liftCapacity)
	{
		const unsigned held = zx::hwrender::ComputeLevelTableCapacity((int)lifts);
		g_scene.liftBuf.Release();
		if (!CreateStructuredBuffer("fua lifts", 4, held * zx::levelmesh::kLiftFloats, NULL, g_scene.liftBuf)) { err = "lift buffer creation failed"; return false; }
		g_scene.liftCapacity = held;
		g_scene.liftsSent = false;
		replaced = true;
	}
	// [rc4l] The dynamic stream's words at the most a frame has wanted, which EnsureDynamicRecords grows.
	if (!g_scene.dynDataBuf)
	{
		const unsigned words = zx::hwrender::ComputeDynWordsCapacity(g_scene.dynWordsPeak);
		if (!CreateStructuredBuffer("fua dynamic data", 4, words, NULL, g_scene.dynDataBuf)) { err = "dynamic data buffer creation failed"; return false; }
		g_scene.dynDataCapacity = words;
		replaced = true;
	}
	// [Doruk-Aksoy] The model geometry at the size held, every model's words sent again.
	if (!g_scene.modelGeoBuf)
	{
		if (!MakeModelGeoBuffer(err)) return false;
		replaced = true;
	}
	return true;
}

bool EnsureScenePipeline(FString &err)
{
	// The sampler is immutable in the PSO, so a filter change means a new PSO. Cheap and rare.
	if (g_pso.world[kWpOpaque] && (g_builtFilter != (int)r_texture_filter || g_builtAniso != (float)r_texture_filter_anisotropic)) ReleaseScenePipelines();
	g_builtFilter = (int)r_texture_filter;
	g_builtAniso = r_texture_filter_anisotropic;
	if (g_pso.world[kWpOpaque] && g_builtCull != (int)fua_dg_cull) ReleaseScenePipelines();
	g_builtCull = (int)fua_dg_cull;
	if (g_pso.world[kWpOpaque] && g_builtPremul != (int)fua_dg_premulblend) ReleaseScenePipelines();
	g_builtPremul = (int)fua_dg_premulblend;
	// [Doruk-Aksoy] The kept shaders were compiled the other way, so they go with the pipelines holding them.
	const int optimize = GetDevice() != NULL && SpirvOptimizeOn(GetDevice()) ? 1 : 0;
	if (g_pso.world[kWpOpaque] && g_builtOptimize != optimize) { ReleaseScenePipelines(); ReleasePostProcess(); ReleaseShaderCache(); }
	g_builtOptimize = optimize;
	// [Doruk-Aksoy] Every pipeline and view target of the 3D is in the scene's format, so a change of fua_dg_scene16 makes them again, the cameras' pictures with them.
	if (g_pso.world[kWpOpaque] && g_builtSceneFormat != SceneColorFormat()) { ReleaseScenePipelines(); ReleaseCameraTargets(); }
	g_builtSceneFormat = SceneColorFormat();
	// [rc4l] The shaders declare the array at its size, so a new size is new pipelines.
	// [Doruk-Aksoy] One cut below the table mid-level turns bindless off for the level, since records hold slots past the new size, which a binding per material never reads.
	if (g_pso.world[kWpOpaque] && g_builtSlots != MaterialSlotCapacity())
	{
		ReleaseScenePipelines();
		if (g_matSlotTable.Size() > MaterialSlotCapacity()) g_matSlotOverflow = true;
	}
	g_builtSlots = MaterialSlotCapacity();
	// [Doruk-Aksoy] The scene shaders carry the array only while the world draws with it, since a binding per material never writes it (Vulkan's VUID-vkCmdDraw-None-08114).
	if (g_pso.world[kWpOpaque] && g_builtArray != BindlessWanted()) ReleaseScenePipelines();
	g_builtArray = BindlessWanted();
	// [Doruk-Aksoy] The level's buffers made or grown whether or not the pipelines are, since a binding holds them and a kept pipeline does not.
	bool replaced = false;
	if (!EnsureLevelBuffers(err, replaced)) return false;
	if (replaced) LevelBuffersReplaced();
	if (g_pso.world[kWpOpaque]) return true;
	auto *dev = GetDevice();
	auto *swap = GetSwapChain();
	if (!dev || !swap) { err = "no device/swapchain"; return false; }

	// [Doruk-Aksoy] Every scene shader asked in one batch, compiled side by side, as one at a time added Direct3D's FXC compiles up to seconds.
	std::vector<ShaderAsk> asks = { { Diligent::SHADER_TYPE_VERTEX, "fua scene VS", kSceneVS.c_str(), -1 }, { Diligent::SHADER_TYPE_VERTEX, "fua dynamic VS", kDynamicVS.c_str(), -1 } };
	for (int s = 0; s <= kWpStageGBuffer; s++) asks.push_back({ Diligent::SHADER_TYPE_PIXEL, kStageNames[s], kStageSources[s], -1 });
	// [Doruk-Aksoy] The translucent stage once more with FUA_PREMUL for the premultiplied sprite pipeline, under fua_dg_premulblend.
	std::string premulSource;
	if (fua_dg_premulblend)
	{
		premulSource = kScenePSTrans;
		premulSource.insert(premulSource.find('\n') + 1, "#define FUA_PREMUL 1\n");
		asks.push_back({ Diligent::SHADER_TYPE_PIXEL, "fua scene PS translucent premultiplied", premulSource.c_str(), -1 });
	}
	const std::vector<Diligent::RefCntAutoPtr<Diligent::IShader>> made = CompileShadersNow(asks);
	Diligent::RefCntAutoPtr<Diligent::IShader> vs = made[0], dynVS = made[1], stages[kWpStageGBuffer + 1];
	bool staged = true;
	for (int s = 0; s <= kWpStageGBuffer; s++)
	{
		stages[s] = made[2 + s];
		staged = staged && stages[s];
	}
	Diligent::RefCntAutoPtr<Diligent::IShader> premulPS;
	if (fua_dg_premulblend)
	{
		premulPS = made.back();
		staged = staged && premulPS;
	}
	Diligent::IShader *psMasked = stages[kWpStageMasked];
	// [rc4l] Ask the SHADER what it declared, before any pipeline has an opinion about it.
	// "Not in the pipeline resource list" has two very different causes -- the shader never declared
	// it, or the layout classified it somewhere else -- and only the shader can tell them apart.
	if (psMasked)
	{
		FString names;
		for (Diligent::Uint32 r = 0; r < psMasked->GetResourceCount(); r++)
		{
			Diligent::ShaderResourceDesc d;
			psMasked->GetResourceDesc(r, d);
			names += " "; names += d.Name;
			if (d.ArraySize > 1) { names += "["; names.AppendFormat("%u", d.ArraySize); names += "]"; }
		}
		g_scenePSResources = names;
		zx::hwrender::DgReport("Diligent scene PS declares (%u):%s\n", psMasked->GetResourceCount(), names.GetChars());
	}
	if (!vs || !dynVS || !staged) { err = "scene shader compilation failed"; return false; }

	// [rc4l] Created once and never replaced, since pipelines that outlive a level change bind it statically and a replaced one is never mapped again.
	if (!g_cb)
	{
		Diligent::BufferDesc cbd;
		cbd.Name = "fua scene constants";
		cbd.Size = sizeof(float) * (zx::hwrender::kSceneConstantFloats + 4 * zx::hwshaders::kTextureUniformSlots);
		cbd.Usage = Diligent::USAGE_DYNAMIC;
		cbd.BindFlags = Diligent::BIND_UNIFORM_BUFFER;
		cbd.CPUAccessFlags = Diligent::CPU_ACCESS_WRITE;
		CreateDeviceBuffer(cbd, nullptr, &g_cb);
	}
	if (!g_cb) { err = "constant buffer creation failed"; return false; }

	if (!g_slotRemapBuf)
	{
		// [Doruk-Aksoy] The remap entries, identity, then every slot's layer row, empty.
		std::vector<unsigned> identity(zx::hwrender::ComputeSlotRemapWords(), 0u);
		for (unsigned i = 0; i < kMaxMaterialSlots; i++) identity[i] = i;
		if (!CreateStructuredBuffer("fua slot remap", sizeof(unsigned), (Diligent::Uint32)identity.size(), &identity[0], g_slotRemapBuf))
		{ err = "slot remap buffer creation failed"; return false; }
	}
	if (!EnsureLightBuffers(err)) return false;
	// [rc4l] The player's sky holes, two vec4s each, created once at kMaxSkyHoles for the same reason: every world pipeline binds them statically.
	// [Doruk-Aksoy] The actor uniform rows follow the holes in the same buffer at their most (FUA_ACTOR_ROWS_STR), so a fua_Material's pipeline needs no binding the plain one lacks.
	if (!g_scene.skyHoleBuf)
	{
		if (!CreateStructuredBuffer("fua sky holes and actor uniforms", 16, zx::levelmesh::kMaxSkyHoles * 2 +
			(zx::actormaterials::kMaxActorMaterials + zx::actormaterials::kMaxActorInstances) * zx::actormaterials::kActorUniformVec4s, NULL, g_scene.skyHoleBuf))
		{ err = "sky hole buffer creation failed"; return false; }
		g_scene.actorUniformsTable = g_scene.actorUniformsDecls = ~0u;
	}

	// [rc4l] Per call, never static: the filter is the engine's at this rebuild, and a static array would keep the first one forever.
	g_sceneSampler = Diligent::SamplerDesc();
	FillSamplerFromEngine(g_sceneSampler);
	g_sceneSampler.AddressU = Diligent::TEXTURE_ADDRESS_WRAP;
	g_sceneSampler.AddressV = Diligent::TEXTURE_ADDRESS_WRAP;
	cycle_t clock;
	clock.Reset();
	clock.Clock();
	for (int pass = 0; pass < kWorldPipelines; pass++)
	{
		const WorldPipelineDesc d = ComputeWorldPipelineDesc(pass);
		const bool premul = premulPS && pass == kWpTransNoCull;
		MakeWorldPipeline(pass, d.level ? vs : dynVS, premul ? premulPS.RawPtr() : stages[d.stage], d.name, g_pso.world[pass], premul);
	}
	// [Doruk-Aksoy] All started before any is waited for, so the pool makes them side by side; a failed one leaves none, for the next frame to try again.
	for (auto &p : g_pso.world)
	{
		if (!p || p->GetStatus(true) != Diligent::PIPELINE_STATE_STATUS_READY)
		{
			for (auto &q : g_pso.world) q.Release();
			err = "scene pipeline creation failed";
			return false;
		}
		BindWorldStatics(p);
	}
	ReleaseWorldSRBs();
	g_matSlotsDirty = true;
	// [rc4l] Nothing to pre-fill: the material array is mutable, so it belongs to each binding and is
	// filled when that binding is made. A pipeline can hand out as many as it likes without the array
	// ever being read from it -- which is exactly the property that was missing when it was static.
	// [Doruk-Aksoy] Every GLDEFS shader's pipeline asked for before is made again with them, so the frame that next shows one does not wait on it.
	for (const std::pair<int, int> &want : g_userWanted) UserScenePSO(want.first, want.second, false);
	LandUserScenePSOs();
	clock.Unclock();
	FString again;
	if (!g_userPSOs.made.empty()) again.Format(", %d GLDEFS shader ones among them made again", (int)g_userPSOs.made.size());
	zx::hwrender::DgReport("vulkan: %d world pipelines made in %.0f ms%s\n", kWorldPipelines + (int)g_userPSOs.made.size(), clock.TimeMS(), again.GetChars());
	return true;
}

// [rc4l] What the last dynamic pass actually drew, split by blend mode.
void SlotReport(int n, FString &out)
{
	ZX_SEAM_UNTIMED("render/slot_report", Main);   // [Doruk-Aksoy] features/handoff: it makes the texture of a slot that has none yet
	out.Format("slots %u, batches %u" "\n", g_matSlotTable.Size(), g_scene.batches.Size());
	for (int i = 0; i < n && (unsigned)i < g_scene.batches.Size(); i++)
	{
		const SceneBatch &b = g_scene.batches[i];
		int slot = -1;
		for (unsigned k = 0; k < g_matSlotTable.Size(); k++)
			if (g_matSlotTable[k].material == b.material && g_matSlotTable[k].translation == 0) { slot = (int)k; break; }
		const char *bname = zx::materials::MaterialName(b.material);
		const char *sname = (slot > 0 && g_matSlotTable[slot].material) ? zx::materials::MaterialName(g_matSlotTable[slot].material) : "-";
		// [rc4l] ...and what the VERTEX actually says, which is the only number the GPU sees.
		// A lookup that agrees with the table proves nothing if the buffer was written against a
		// different table.
		const unsigned int pidx = (b.first < g_scene.cpuVerts.Size()) ?
			(unsigned int)(g_scene.cpuVerts[b.first].pieceIndex + 0.5f) : 0xffffffffu;
		const int inVB = (pidx < g_scene.pieces.Size()) ?
			(int)(g_scene.pieces[pidx].matSlot + 0.5f) : -1;
		// The view itself, because two slots resolving to ONE view is the signature of a cache keyed
		// on an address that two different materials have held.
		const void *srv = (slot > 0) ? (const void *)GetMaterialSRV(g_matSlotTable[slot].material,
			g_matSlotTable[slot].translation) : NULL;
		const char *vname = (inVB > 0 && (unsigned)inVB < g_matSlotTable.Size() && g_matSlotTable[inVB].material) ?
			zx::materials::MaterialName(g_matSlotTable[inVB].material) : "-";
		out.AppendFormat("  batch %d verts %u..%u material %s -> slot %d holding %s (view %p) | vertex says %d = %s" "\n",
			i, b.first, b.first + b.count, bname, slot, sname, srv, inVB, vname);
	}
}

// [Doruk-Aksoy] How many slots are pinned, the white one among them.
static int PinnedSlotCount()
{
	int n = 0;
	for (const SlotState &st : g_slotState) n += st.pinned ? 1 : 0;
	return n;
}

// [rc4l] The slot table, for a pass that fills a material array of its own.
const TArray<MatSlot> &MaterialSlots() { return g_matSlotTable; }

int MaterialSlotsUnfilled(int matSlot, int brightSlot)
{
	return zx::hwrender::ComputeSlotsChangedAfterFill(g_slotChanged, matSlot, brightSlot, g_worldFilledGen);
}

uint32_t MaterialSlotGeneration() { return g_slotGen; }

void MaterialSlotsToWrite(uint32_t filledGen, bool fresh, std::vector<unsigned> &out)
{
	zx::hwrender::ComputeSlotsToWrite(g_slotChanged, filledGen, fresh, MaterialSlotCapacity(), out);
}

void MaterialSlotStats(FString &out)
{
	out.Format("material slots: %d of %u in the table, %d pinned, %d recycled since load, bindless %s, scene array %s",
		MaterialSlotCount(), MaterialSlotCapacity(), PinnedSlotCount(), g_slotsRecycled, BindlessActive() ? "on" : "off", g_builtArray ? "on" : "off");
}

// [rc4l] The slot table now describes the level being uploaded, so the array may be filled from it.
void MarkMaterialSlotsCurrent() { g_bindlessGen = zx::levelmesh::LevelGeneration(); }

}} // namespace zx::hwrender
