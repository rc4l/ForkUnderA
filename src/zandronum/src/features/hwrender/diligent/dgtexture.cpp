// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Milestone 6: materials. The engine's textures, uploaded into Diligent.
//
// This is the seam where the port stops being a demo. Geometry was easy -- interleaved floats are
// interleaved floats. Textures are where the engine's own subsystem has to be met: FMaterial owns
// composition (multipatch), translation, hires replacement and expansion, and it hands back a plain
// RGBA buffer only through CreateTexBuffer.
//
// So that is exactly the seam used: ask FMaterial for RGBA bytes, upload them to a Diligent texture,
// and cache by FMaterial* identity. Everything Doom-specific about how those bytes were produced
// stays on the engine side, and the backend sees a texture. It is also what makes this portable --
// the same call would feed a Metal or D3D12 backend unchanged.
//
// [rc4l] Animation (slotremap_compute), warps and brightmaps are the scene shader's, and each translation is its own cache entry.

#include "c_dispatch.h"
#include "c_console.h"

#ifdef FUA_DILIGENT

#include "RenderDevice.h"
#include "DeviceContext.h"
#include "Texture.h"
#include "TextureView.h"
#include "RefCntAutoPtr.hpp"
#include "features/hwrender/diligent/dgdevice.h"   // [rc4l] CreateDeviceTexture
#include "features/handoff/effects.h"   // [Doruk-Aksoy] RunOrQueueFor
#include "features/hwrender/diligent/dgreport.h"   // [Doruk-Aksoy] DgReport
#include "features/hwrender/diligent/dgplatform.h"   // [Doruk-Aksoy] Fua_KeepWindowResponsive

#include "features/materials/materials.h"
#include "features/hwrender/computation/materialindex_compute.h"
#include "features/hwrender/computation/texfilter_compute.h"   // [rc4l] ComputeMaterialMips
#include "features/hwrender/computation/precache_compute.h"
#include "features/hwrender/computation/d3dapi_compute.h"   // [Doruk-Aksoy] ComputeMipsNeedRenderTarget
#include "features/hwrender/backendonly.h"   // [Doruk-Aksoy] ChosenBackendApi
#include "features/hwrender/diligent/dgshared.h"   // [rc4l] UploadFlushing, NoteUploadSent
#include "features/fua-caching/fua_caching.h"   // [rc4l] FUA_CachingMode
#include "features/telemetry/telemetry.h"
#include "tarray.h"
#include "c_cvars.h"
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <thread>
#include <vector>



// [rc4l] Mip chains for materials. On by default: point-sampling a 64x64 Doom texture across a
// long vista aliases badly, and GL has always mipmapped. Off is the A/B for a cut-out texture that
// has lost its shape at distance -- see the note at the CreateTexture below.
CVAR(Bool, fua_dg_mips, true, CVAR_ARCHIVE)
// [Doruk-Aksoy] Off uploads each sprite's whole framed canvas instead of only its visible pixels, the A/B for the crop being exact.
CVAR(Bool, fua_dg_sprite_crop, true, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)
// [Doruk-Aksoy] Off leaves a long precache marked Not Responding, the A/B for the peek keeping it responsive.
CVAR(Bool, fua_dg_precache_responsive, true, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)
// [Doruk-Aksoy] Milliseconds the precache waits for each material it makes, a slow machine's load on a small map for the check above.
CVAR(Int, fua_debug_precache_stall_ms, 0, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)
EXTERN_CVAR(Int, r_texture_filter)

namespace zx { namespace hwrender {

Diligent::ITextureView *GetCameraSRV(const void *material);

Diligent::IRenderDevice *GetDevice();
Diligent::IDeviceContext *GetContext();

// [rc4l] Keyed on (material, TRANSLATION), not material alone.
//
// ZDoom draws coloured text by handing DrawTexture a palette remap, so the same font glyph is a
// different image in gold, red or grey. Ignoring the translation uploaded every glyph with the base
// palette, which left the menu tabs and the console dim and muddy while graphic menu items -- which
// carry no translation -- looked perfect. That asymmetry is the tell.
struct TexEntry
{
	const void *material;
	int         translation;
	Diligent::RefCntAutoPtr<Diligent::ITexture> tex;
	Diligent::ITextureView *srv;
	const void *twinBase = nullptr;   // [Doruk-Aksoy] the base layer it is kept in g_twinIndex under, NULL when it is not
	int twinSlot = 0;
	bool maskedAfter = false;         // [Doruk-Aksoy] the masked flag its pixels left on their texture, for a material taking this texture instead
};

static TArray<TexEntry> g_textures;
// [rc4l] Each texture's place in g_textures by material and translation, so a lookup does not walk thousands of sprite frames.
static zx::hwrender::MaterialIndex g_textureIndex;
// [Doruk-Aksoy] A made texture's place by its pixels' base layer and ComputeTwinSlot, so materials of one picture, as TEXTURES sprites renaming one PNG, share it.
static zx::hwrender::MaterialIndex g_twinIndex;

static void KeepTexture(const TexEntry &e)
{
	zx::hwrender::ComputeMaterialIndexInsert(g_textureIndex, e.material, e.translation, (int)g_textures.Size());
	if (e.twinBase != nullptr)
	{
		// [Doruk-Aksoy] A forgotten texture's key gives way to the one made in its place.
		const int stale = zx::hwrender::ComputeMaterialIndexFind(g_twinIndex, e.twinBase, e.twinSlot);
		if (stale >= 0 && !g_textures[stale].tex) zx::hwrender::ComputeMaterialIndexErase(g_twinIndex, e.twinBase, e.twinSlot);
		zx::hwrender::ComputeMaterialIndexInsert(g_twinIndex, e.twinBase, e.twinSlot, (int)g_textures.Size());
	}
	g_textures.Push(e);
}
static Diligent::RefCntAutoPtr<Diligent::ITexture> g_white;
static Diligent::ITextureView *g_whiteSRV = NULL;

// [rc4l] Stand-in for a material that will not upload, so a failed texture shows as flat white
// rather than as missing geometry -- an important distinction when eyeballing a port.
static Diligent::ITextureView *EnsureWhite()
{
	if (g_whiteSRV) return g_whiteSRV;
	auto *dev = GetDevice();
	if (!dev) return NULL;

	static const unsigned int px[4] = { 0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu };
	Diligent::TextureDesc td;
	td.Name = "fua white";
	td.Type = Diligent::RESOURCE_DIM_TEX_2D;
	td.Width = 2; td.Height = 2;
	td.Format = Diligent::TEX_FORMAT_RGBA8_UNORM;
	td.BindFlags = Diligent::BIND_SHADER_RESOURCE;
	td.Usage = Diligent::USAGE_IMMUTABLE;
	td.MipLevels = 1;

	Diligent::TextureSubResData sub;
	sub.pData = px;
	sub.Stride = 2 * 4;
	Diligent::TextureData data;
	data.pSubResources = &sub;
	data.NumSubresources = 1;

	CreateDeviceTexture(td, &data, &g_white);
	if (g_white) g_whiteSRV = g_white->GetDefaultView(Diligent::TEXTURE_VIEW_SHADER_RESOURCE);
	return g_whiteSRV;
}

// Upload one FMaterial into a Diligent texture, or return the cached view.
Diligent::ITextureView *GetMaterialSRV(const void *materialPtr, int translation);
bool MaterialsWithMips();
void UpdateSpriteCropping();

// [rc4l] A 1x1 BLACK texture, which is what "this material has no brightmap" looks like.
//
// The brightmap shader ADDS its texel to the lit colour, so black is the identity and every
// material can be given a brightmap unconditionally. That removes the alternative -- a per-batch
// "has brightmap" flag, a branch in the shader, and a second pipeline permutation -- in exchange
// for one 4-byte texture.
static Diligent::RefCntAutoPtr<Diligent::ITexture> g_black;
static Diligent::ITextureView *EnsureBlack()
{
	if (!g_black)
	{
		auto *dev = GetDevice();
		if (!dev) return NULL;
		const unsigned char px[4] = { 0, 0, 0, 0 };
		Diligent::TextureDesc td;
		td.Name = "fua brightmap none";
		td.Type = Diligent::RESOURCE_DIM_TEX_2D;
		td.Width = 1; td.Height = 1; td.MipLevels = 1;
		td.Format = Diligent::TEX_FORMAT_RGBA8_UNORM;
		td.BindFlags = Diligent::BIND_SHADER_RESOURCE;
		td.Usage = Diligent::USAGE_IMMUTABLE;
		Diligent::TextureSubResData sub;
		sub.pData = px;
		sub.Stride = 4;
		Diligent::TextureData data;
		data.pSubResources = &sub;
		data.NumSubresources = 1;
		CreateDeviceTexture(td, &data, &g_black);
		if (!g_black) return NULL;
	}
	return g_black->GetDefaultView(Diligent::TEXTURE_VIEW_SHADER_RESOURCE);
}

// [rc4l] The brightmap layer of a material, or black when it has none.
//
// GZDoom attaches one in FMaterial's constructor: CreateDefaultBrightmap fills gl_info.Brightmap
// from the texture's fullbright-marked texels or from a GLDEFS `brightmap` lump, and the material
// then takes shader index 3. Reading gl_info.Brightmap is reading the decision the engine already
// made rather than re-deriving which texels ought to glow -- see the divergence-triage skill.
//
// The brightmap is uploaded by handing it back through the ordinary material path, so it shares the
// cache, the format handling and the mip generation, and there is no second upload path to keep in
// step with the first.
Diligent::ITextureView *GetBrightmapSRV(const void *materialPtr)
{
	if (materialPtr == NULL) return EnsureBlack();
	const void *bm = zx::materials::MaterialBrightmap(materialPtr);
	if (bm == NULL || bm == materialPtr) return EnsureBlack();
	Diligent::ITextureView *srv = GetMaterialSRV(bm, 0);
	// [rc4l] GetMaterialSRV falls back to WHITE when it cannot produce a texture -- a sane default
	// for a base layer, and catastrophic for a brightmap, which is ADDED to the lit fragment. A white
	// brightmap saturates the surface to solid white, which is what a warped or canvas-backed
	// brightmap did here. Failure has to mean black, so the fallback is checked for by identity
	// rather than trusted to be harmless.
	if (srv == NULL || srv == EnsureWhite()) return EnsureBlack();
	return srv;
}

// [Doruk-Aksoy] One material's texture on its way: its pixels and description from BeginMaterial, its texture once made.
struct MaterialMake
{
	const void *material = nullptr;
	int translation = 0;
	unsigned char *pixels = nullptr;
	int w = 0, h = 0;
	bool mips = false;
	Diligent::TextureDesc td;
	FString name;
	Diligent::RefCntAutoPtr<Diligent::ITexture> tex;
	const void *twinBase = nullptr;   // [Doruk-Aksoy] its pixels' base layer, NULL for a material without one
	bool smoothed = false;            // [Doruk-Aksoy] as MaterialPixels reported it
	bool cropped = false;             // [Doruk-Aksoy] a sprite's material whose texture holds only its crop
};

// [Doruk-Aksoy] True with m's material and translation set when the material's texture must be made, else false with the view it already has (cached, a camera's, or white) in have.
static bool PrepareMaterial(const void *materialPtr, int translation, MaterialMake &m, Diligent::ITextureView *&have)
{
	// [rc4l] Normalise the translation exactly as GL binding a material does, because the number arrives
	// in one of two different namespaces and they are indistinguishable by sign alone at the call
	// site that consumes it.
	//
	// Negative means "already a FTranslationPalette index, negate it". Positive means "a game
	// translation" -- an actor's thing->Translation -- which has to be looked up to get the internal
	// index. Feeding a game translation straight to CreateTexBuffer indexes the palette array with a
	// number from the wrong namespace, and the sprite comes out as scattered rainbow pixels, which is
	// what capturing GLSprite::translation without this did.
	translation = zx::materials::MaterialTranslation(translation);

	if (materialPtr == NULL) { have = EnsureWhite(); return false; }

	// [rc4l] Canvas textures are resolved BEFORE the cache, and never enter it.
	//
	// This check used to sit after the cache lookup, which made it useless: on the first frame the
	// camera has not been rendered yet, so the lookup missed, execution fell through to
	// CreateTexBuffer, and the noise it returned was cached forever. Every later call hit that entry
	// and never reached the camera at all. A camera's view changes every frame, so it has no business
	// in a cache keyed on identity in the first place.
	{
		zx::materials::MaterialInfo info;
		if (zx::materials::DescribeMaterial(materialPtr, info) && info.canvas)
		{
			Diligent::ITextureView *cam = GetCameraSRV(materialPtr);
			have = cam ? cam : EnsureWhite();
			return false;
		}
	}

	const int kept = zx::hwrender::ComputeMaterialIndexFind(g_textureIndex, materialPtr, translation);
	if (kept >= 0) { have = g_textures[kept].srv; return false; }

	auto *dev = GetDevice();
	if (!dev) { have = EnsureWhite(); return false; }
	// [Doruk-Aksoy] A material whose picture another's texture already holds takes that texture, its texture's masked flag as the copy would have left it.
	const void *base = nullptr;
	bool smooths = false, cropped = false;
	if (zx::materials::MaterialPixelOrigin(materialPtr, base, smooths, cropped))
	{
		const int twin = zx::hwrender::ComputeMaterialIndexFind(g_twinIndex, base, zx::hwrender::ComputeTwinSlot(translation, smooths, cropped));
		if (twin >= 0 && g_textures[twin].tex)
		{
			TexEntry e = g_textures[twin];
			e.material = materialPtr;
			e.translation = translation;
			e.twinBase = nullptr;
			zx::materials::SetMaterialTextureMasked(materialPtr, e.maskedAfter);
			KeepTexture(e);
			have = e.srv;
			return false;
		}
	}
	m.material = materialPtr;
	m.translation = translation;
	m.twinBase = base;
	m.cropped = cropped;
	return true;
}

// [Doruk-Aksoy] The key MaterialPixelOrigin gives a prepared material now, for telling a batch's materials of one picture apart; false without a base layer.
static bool TwinKeyNow(const MaterialMake &m, const void *&base, int &slot)
{
	bool smooths = false, cropped = false;
	if (m.twinBase == nullptr || !zx::materials::MaterialPixelOrigin(m.material, base, smooths, cropped)) return false;
	slot = zx::hwrender::ComputeTwinSlot(m.translation, smooths, cropped);
	return true;
}

// [Doruk-Aksoy] True with a prepared m's texture described for FinishMaterial when it has pixels, else false with white kept for it in have.
static bool DescribeMaterialTexture(MaterialMake &m, Diligent::ITextureView *&have)
{
	const void *materialPtr = m.material;
	const int translation = m.translation, w = m.w, h = m.h;
	if (m.pixels == NULL)
	{
		TexEntry e; e.material = materialPtr; e.translation = translation; e.srv = EnsureWhite();
		KeepTexture(e);
		have = e.srv;
		return false;
	}

	Diligent::TextureDesc &td = m.td;
	// [rc4l] Tagged as every material is, for gpu/mem/tag/ and a soak, and named for fua_dg_made by its texture, or its size for one without a name such as a font's glyph.
	td.Name = "fua material";
	FString &name = m.name;
	name = zx::materials::MaterialName(materialPtr);
	if (name.Compare("?") == 0) name.Format("unnamed %dx%d", w, h);
	if (translation != 0) name.AppendFormat(" translated %d", translation);
	td.Type = Diligent::RESOURCE_DIM_TEX_2D;
	td.Width = (Diligent::Uint32)w;
	td.Height = (Diligent::Uint32)h;
	td.Format = Diligent::TEX_FORMAT_RGBA8_UNORM;
	// [rc4l] BIND_RENDER_TARGET is required alongside SHADER_RESOURCE for GenerateMips -- Diligent
	// builds the chain by rendering into each level. Without it CreateTexture fails outright and
	// every material silently fell back to the white placeholder (a convincingly blank world).
	const bool mips = m.mips = MaterialsWithMips();
	// [Doruk-Aksoy] ...except on Direct3D 12, whose GenerateMips is a compute pass (ComputeMipsNeedRenderTarget).
	td.BindFlags = mips && ComputeMipsNeedRenderTarget(ChosenBackendApi()) ? Diligent::BIND_SHADER_RESOURCE | Diligent::BIND_RENDER_TARGET : Diligent::BIND_SHADER_RESOURCE;
	// [rc4l] Mipmapped. Point-sampling a 64x64 Doom texture across a Sunder-sized vista aliases
	// badly at distance -- the GL renderer has always mipmapped, so a port that does not is not
	// comparable to look at. MipLevels 0 means "full chain"; GENERATE_MIPS lets the GPU build it.
	td.Usage = Diligent::USAGE_DEFAULT;
	// [rc4l] Switchable, because mipmapping and ALPHA TESTING do not compose.
	//
	// A cut-out texture stores its shape in alpha, and averaging four texels averages the shape
	// with it: a few levels down the mask is grey everywhere and the discard threshold either
	// keeps the lot or drops the lot. The RGB it averages in comes from the TRANSPARENT texels
	// too, which carry whatever colour the palette left behind them and were never meant to be
	// seen. See docs/mapbake-invalidation.md for the case that found this.
	td.MipLevels = mips ? 0 : 1;
	td.MiscFlags = mips ? Diligent::MISC_TEXTURE_FLAG_GENERATE_MIPS : Diligent::MISC_TEXTURE_FLAG_NONE;
	return true;
}

// [Doruk-Aksoy] True with m ready for FinishMaterial when the material's texture must be made, else false with the view it already has in have.
static bool BeginMaterial(const void *materialPtr, int translation, MaterialMake &m, Diligent::ITextureView *&have)
{
	if (!PrepareMaterial(materialPtr, translation, m, have)) return false;
	ZX_ZONE("gpu/make_material");   // [rc4l] a material's pixels made, which a frame drawing it first waits on, its upload and mips following in FinishMaterial
	// [rc4l] A warp texture's pixels are its unwarped source, so it uploads as is and ripples in the scene shader.
	m.pixels = zx::materials::MaterialPixels(m.material, m.translation, m.w, m.h, &m.smoothed);
	return DescribeMaterialTexture(m, have);
}

// [Doruk-Aksoy] A begun material's texture made when the caller did not make it, its pixels uploaded and mipped, and kept.
static Diligent::ITextureView *FinishMaterial(MaterialMake &m)
{
	// [rc4l] Create EMPTY, then write mip 0 and let the GPU build the rest. Passing initial data here
	// is what a single-mip texture does; with a full chain requested Diligent demands init data for
	// every level ("7 expected, while 1 provided") and refuses to create the texture at all. Since
	// levels 1..n are exactly what GenerateMips is for, the only honest way to ask is to hand over
	// level 0 separately.
	TexEntry e;
	e.material = m.material;
	e.translation = m.translation;
	if (m.tex) e.tex = m.tex;
	else CreateDeviceTexture(m.td, NULL, &e.tex, m.name.GetChars());

	if (e.tex)
	{
		Diligent::Box box;
		box.MinX = 0; box.MaxX = (Diligent::Uint32)m.w;
		box.MinY = 0; box.MaxY = (Diligent::Uint32)m.h;
		Diligent::TextureSubResData sub;
		sub.pData = m.pixels;
		sub.Stride = (Diligent::Uint64)m.w * 4;
		GetContext()->UpdateTexture(e.tex, 0, 0, box, sub,
			Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION,
			Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
		NoteTextureWritten(e.tex);
		NoteUploadSent(GetContext(), (size_t)m.w * m.h * 4);
	}
	delete[] m.pixels;
	m.pixels = nullptr;

	e.srv = e.tex ? e.tex->GetDefaultView(Diligent::TEXTURE_VIEW_SHADER_RESOURCE) : EnsureWhite();
	if (e.tex && e.srv && m.mips) GetContext()->GenerateMips(e.srv);
	// [Doruk-Aksoy] Kept by its picture too, for the materials sharing it.
	if (e.tex && m.twinBase != nullptr)
	{
		e.twinBase = m.twinBase;
		e.twinSlot = zx::hwrender::ComputeTwinSlot(m.translation, m.smoothed, m.cropped);
		e.maskedAfter = zx::materials::MaterialTextureMasked(m.material);
	}
	KeepTexture(e);
	return e.srv;
}

Diligent::ITextureView *GetMaterialSRV(const void *materialPtr, int translation)
{
	MaterialMake m;
	Diligent::ITextureView *have = nullptr;
	return BeginMaterial(materialPtr, translation, m, have) ? FinishMaterial(m) : have;
}

// [Doruk-Aksoy] One made material's untranslated texture written again from its pixels, nothing when it was never made or changed size.
static void RefreshMaterialPixels(const void *materialPtr)
{
	const int kept = zx::hwrender::ComputeMaterialIndexFind(g_textureIndex, materialPtr, 0);
	if (kept < 0 || !g_textures[kept].tex || GetContext() == NULL) return;
	const TexEntry &e = g_textures[kept];
	int w = 0, h = 0;
	unsigned char *buf = zx::materials::MaterialPixels(materialPtr, 0, w, h);
	const Diligent::TextureDesc &td = e.tex->GetDesc();
	if (buf != NULL && (int)td.Width == w && (int)td.Height == h)
	{
		Diligent::Box box;
		box.MaxX = (Diligent::Uint32)w;
		box.MaxY = (Diligent::Uint32)h;
		Diligent::TextureSubResData sub;
		sub.pData = buf;
		sub.Stride = (Diligent::Uint64)w * 4;
		GetContext()->UpdateTexture(e.tex, 0, 0, box, sub,
			Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION,
			Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
		NoteTextureWritten(e.tex);
		NoteUploadSent(GetContext(), (size_t)w * h * 4);
		if (td.MipLevels != 1 && e.srv != NULL) GetContext()->GenerateMips(e.srv);
	}
	delete[] buf;
}

void RefreshTexturePixels(FTexture *texture)
{
	for (int expand = 0; expand < 2; expand++)
	{
		zx::materials::MaterialRef m = NULL;
		if (zx::materials::MaterialIfMade(texture, expand != 0, m) && m != NULL) RefreshMaterialPixels(m);
	}
	// [Doruk-Aksoy] The cropped sprite too, whose texture is cut from the framed picture.
	zx::materials::MaterialRef m = NULL;
	if (zx::materials::MaterialIfMadeCropped(texture, m) && m != NULL) RefreshMaterialPixels(m);
}

// [Doruk-Aksoy] A material and the translation it is asked in, as GetMaterialSRV takes them, for the precache to make in batches.
struct MaterialAsk
{
	const void *material;
	int translation;
};

// [Doruk-Aksoy] The most pixel bytes of distinct pictures the precache decodes ahead at once.
static const size_t kAheadBytes = size_t(128) << 20;

// [Doruk-Aksoy] Where the precache's time goes: pixels made, textures made, pixels sent and mipped.
struct PrecacheTimes
{
	int64_t pixelsNs = 0, createNs = 0, sendNs = 0;
};

// [Doruk-Aksoy] When the precache last could peek, and its longest stretch without a chance to, which the precache's report gives.
static int64_t s_peekCalledNs = 0, s_peekLongestNs = 0;

// [Doruk-Aksoy] Lets the window system see the precache still reads messages, at most once each kResponsiveIntervalNs.
static void KeepResponsive()
{
	static int64_t last = 0;
	const int64_t now = zx::telemetry::NowNs();
	s_peekLongestNs = (std::max)(s_peekLongestNs, now - s_peekCalledNs);
	s_peekCalledNs = now;
	if (fua_dg_precache_responsive && ComputeResponsiveDue(last, now, kResponsiveIntervalNs)) Fua_KeepWindowResponsive();
}

// [Doruk-Aksoy] Each ask's texture made as GetMaterialSRV makes it, a batch's pixels first and then its textures together (CreateDeviceTextures), so a device that waits on each texture waits on a batch's at once.
static void MakeMaterials(const std::vector<MaterialAsk> &asks, PrecacheTimes &times)
{
	ZX_ZONE("load/precache_make");   // [Doruk-Aksoy] the asked materials' textures made, pixels to upload
	const size_t kBatch = 512;
	std::vector<MaterialMake> batch;
	batch.reserve(kBatch);
	// [Doruk-Aksoy] Each ask's translation as BeginMaterial reads it, and the texture its pixels come from when it is not made already, to decode ahead.
	std::vector<const void *> sources(asks.size(), NULL);
	std::vector<int> normals(asks.size());
	for (size_t i = 0; i < asks.size(); i++)
	{
		normals[i] = zx::materials::MaterialTranslation(asks[i].translation);
		if (zx::hwrender::ComputeMaterialIndexFind(g_textureIndex, asks[i].material, normals[i]) < 0) sources[i] = zx::materials::MaterialPixelSource(asks[i].material);
	}
	for (size_t at = 0; at < asks.size(); at += kBatch)
	{
		batch.clear();
		const int64_t t0 = zx::telemetry::NowNs();
		zx::hwrender::MaterialIndex begun;
		// [Doruk-Aksoy] The batch's pictures by twin key, and the asks of a picture already in the batch, which take its texture once it is made.
		zx::hwrender::MaterialIndex pictures;
		std::vector<MaterialAsk> followers;
		const size_t count = (std::min)(asks.size() - at, kBatch);
		std::vector<zx::materials::PixelsAsk> pixels;
		zx::materials::ForEachWindowDecodedAhead(&sources[at], &normals[at], count, kAheadBytes, [&](size_t begin, size_t end) {
			const size_t first = batch.size();
			for (size_t j = begin; j < end; j++)
			{
				const size_t i = at + j;
				KeepResponsive();
				if (zx::hwrender::ComputeMaterialIndexFind(begun, asks[i].material, normals[i]) >= 0) continue;
				batch.emplace_back();
				Diligent::ITextureView *have = nullptr;
				if (!PrepareMaterial(asks[i].material, asks[i].translation, batch.back(), have)) { batch.pop_back(); continue; }
				const void *base = nullptr;
				int slot = 0;
				if (TwinKeyNow(batch.back(), base, slot))
				{
					if (zx::hwrender::ComputeMaterialIndexFind(pictures, base, slot) >= 0) { batch.pop_back(); followers.push_back(asks[i]); continue; }
					zx::hwrender::ComputeMaterialIndexInsert(pictures, base, slot, (int)batch.size() - 1);
				}
				zx::hwrender::ComputeMaterialIndexInsert(begun, asks[i].material, normals[i], (int)batch.size() - 1);
			}
			// [Doruk-Aksoy] The window's pixels made together, its decoded pictures' on the pool, then described in order.
			pixels.assign(batch.size() - first, zx::materials::PixelsAsk());
			for (size_t k = first; k < batch.size(); k++) pixels[k - first] = { batch[k].material, batch[k].translation };
			zx::materials::MaterialPixelsMany(pixels.data(), pixels.size());
			size_t kept = first;
			for (size_t k = first; k < batch.size(); k++)
			{
				MaterialMake &m = batch[k];
				KeepResponsive();
				const zx::materials::PixelsAsk &p = pixels[k - first];
				m.pixels = p.pixels;
				m.w = p.width;
				m.h = p.height;
				m.smoothed = p.smoothed;
				Diligent::ITextureView *have = nullptr;
				if (!DescribeMaterialTexture(m, have)) continue;
				if (kept != k) batch[kept] = std::move(m);
				kept++;
			}
			batch.resize(kept);
		});
		const int64_t t1 = zx::telemetry::NowNs();
		std::vector<DeviceTextureAsk> made;
		made.reserve(batch.size());
		// [Doruk-Aksoy] RawDblPtr, as operator& hands back a proxy that dies before the textures are made.
		for (MaterialMake &m : batch) made.push_back({ &m.td, m.name.GetChars(), m.tex.RawDblPtr() });
		CreateDeviceTextures(made);
		const int64_t t2 = zx::telemetry::NowNs();
		for (MaterialMake &m : batch) { FinishMaterial(m); KeepResponsive(); }
		for (const MaterialAsk &f : followers) GetMaterialSRV(f.material, f.translation);
		times.pixelsNs += t1 - t0;
		times.createNs += t2 - t1;
		times.sendNs += zx::telemetry::NowNs() - t2;
	}
}

// [rc4l] What TexMan.PrecacheLevel marked, waiting for the level's set-up, which comes after it.
static PrecacheQueue g_precache;

void ForgetQueuedMaterials()
{
	g_precache = PrecacheQueue();
}

void QueueMaterialPrecache(const void *texture, int hits)
{
	ComputePrecacheQueueAdd(g_precache, texture, hits);
}

// [rc4l] A decal template's graphic with its translation and whether its red is its alpha, made with the level's precache as its marks will ask for it; the caching feature sends them here.
static void QueueDecalPrecache(const void *texture, int translation, bool redToAlpha)
{
	ComputePrecacheQueueAddDecal(g_precache, texture, translation, redToAlpha);
}
static const bool s_decalsQueued = (FUA_SetDecalPrecache(QueueDecalPrecache), true);

void PrecacheQueuedMaterials()
{
	Diligent::IRenderDevice *dev = GetDevice();
	if (dev == NULL || (g_precache.entries.empty() && g_precache.decals.empty())) return;
	ZX_ZONE("load/precache_backend");   // [rc4l] the level's marked textures made on the backend
	UploadFlushing flushing;
	const int64_t started = zx::telemetry::NowNs();
	s_peekCalledNs = started;
	s_peekLongestNs = 0;
	const int mode = FUA_CachingMode();
	const bool mips = MaterialsWithMips();
	UpdateSpriteCropping();
	const unsigned long long localMemory = dev->GetAdapterInfo().Memory.LocalMemory;
	const size_t budget = ComputePrecacheBudget(dev->GetDeviceInfo().Type == Diligent::RENDER_DEVICE_TYPE_WEBGPU, FUA_CachingBudgetMb(), localMemory);
	size_t spent = 0;
	int made = 0, skipped = 0;
	// [Doruk-Aksoy] Materials wanted and skipped by PrecacheTier, with the first skipped names, for fua_dg_verbose.
	int tierWanted[4] = { 0, 0, 0, 0 }, tierSkipped[4] = { 0, 0, 0, 0 };
	FString skippedNames;
	PrecacheTimes times;
	std::vector<MaterialAsk> asks;
	const std::vector<PrecacheEntry> entries = ComputePrecacheQueueTake(g_precache);
	// [Doruk-Aksoy] Bit 1 << expand of each entry set for each of its materials not made yet, each weighed against the budget once it is made and its size known.
	std::vector<unsigned char> wanted(entries.size(), 0);
	// [Doruk-Aksoy] Each wanted entry's picture, decoded once for both materials (a sprite's trim reads it as its material is made, then its pixels), and cleared once the budget is spent so nothing more is decoded.
	std::vector<const void *> sources(entries.size(), NULL);
	const std::vector<int> untranslated(entries.size(), 0);
	// [Doruk-Aksoy] The pictures spent for, by twin key, so materials sharing one texture spend it once.
	zx::hwrender::MaterialIndex spentPictures;
	bool full = false;
	// [Doruk-Aksoy] The material an entry is drawn with: a face sprite's through MaterialForSprite, so its texture may hold only its crop.
	auto materialOf = [&](size_t i, int expand) {
		return expand ? zx::materials::MaterialForSprite(entries[i].texture) : zx::materials::MaterialForTexture(entries[i].texture, false);
	};
	auto selectEntries = [&](size_t from, size_t to) {
		for (size_t i = from; i < to; i++)
		{
			const PrecacheAsk ask = ComputePrecacheAsk(entries[i].hits, mode);
			for (int expand = 1; expand >= 0; expand--)
			{
				if (!(expand ? ask.expanded : ask.plain)) continue;
				zx::materials::MaterialRef have = NULL;
				const bool known = expand ? zx::materials::MaterialIfMadeSprite(entries[i].texture, have) : zx::materials::MaterialIfMade(entries[i].texture, false, have);
				if (known && (have == NULL || zx::hwrender::ComputeMaterialIndexFind(g_textureIndex, have, 0) >= 0)) continue;
				wanted[i] |= (unsigned char)(1 << expand);
				if (sources[i] == NULL) sources[i] = zx::materials::TexturePixelSource(entries[i].texture, expand != 0);
			}
		}
	};
	// [Doruk-Aksoy] Whether a made material fits what is left of the budget at its texture's real size, a picture another material already holds or spent for costing nothing.
	auto spend = [&](const void *mat) {
		const void *base = nullptr;
		bool smooths = false, cropped = false;
		const bool pictured = zx::materials::MaterialPixelOrigin(mat, base, smooths, cropped);
		const int slot = zx::hwrender::ComputeTwinSlot(0, smooths, cropped);
		if (pictured)
		{
			const int twin = zx::hwrender::ComputeMaterialIndexFind(g_twinIndex, base, slot);
			if ((twin >= 0 && g_textures[twin].tex) || zx::hwrender::ComputeMaterialIndexFind(spentPictures, base, slot) >= 0) return true;
		}
		int w = 0, h = 0;
		zx::materials::MaterialTextureSize(mat, w, h);
		if (!ComputePrecacheSpend(spent, ComputeMaterialBytes(w, h, mips), budget)) return false;
		if (pictured) zx::hwrender::ComputeMaterialIndexInsert(spentPictures, base, slot, 0);
		return true;
	};
	auto skip = [&](size_t i, int tier) {
		skipped++;
		if (tierSkipped[tier]++ < 8) skippedNames.AppendFormat(" %s(%d)", zx::materials::TextureName(entries[i].texture), tier);
	};
	// [Doruk-Aksoy] The wanted materials of the entries in [from, to), made in windows whose pictures are decoded ahead, until less than a megabyte of the budget is left.
	auto makeEntries = [&](size_t from, size_t to) {
		zx::materials::ForEachWindowDecodedAhead(sources.data() + from, untranslated.data() + from, to - from, kAheadBytes, [&](size_t begin, size_t end) {
			asks.clear();
			// [Doruk-Aksoy] The window's sprites trimmed on the pool first, so making their materials below builds no picture.
			if (!full)
			{
				ZX_ZONE("load/trim_ahead");
				std::vector<const void *> sprites;
				for (size_t i = from + begin; i < from + end; i++)
					if (wanted[i] & 2) sprites.push_back(entries[i].texture);
				zx::materials::TrimSpritesAhead(sprites.data(), sprites.size());
			}
			for (size_t i = from + begin; i < from + end; i++)
			{
				for (int expand = 0; expand < 2; expand++)
				{
					if (!(wanted[i] & (1 << expand))) continue;
					KeepResponsive();
					if (fua_debug_precache_stall_ms > 0) std::this_thread::sleep_for(std::chrono::milliseconds(fua_debug_precache_stall_ms));
					const int tier = ComputePrecacheTier(entries[i].hits);
					if (full) { skip(i, tier); continue; }
					const void *mat = NULL;
					{
						ZX_ZONE("load/precache_material");   // [Doruk-Aksoy] an entry's material made, a sprite's trim among it
						mat = materialOf(i, expand);
					}
					if (mat == NULL) continue;
					if (!spend(mat))
					{
						skip(i, tier);
						full = budget - spent < ((size_t)1 << 20);
						continue;
					}
					tierWanted[tier]++;
					asks.push_back({ mat, 0 });
					// [Doruk-Aksoy] Its brightmap, as GetBrightmapSRV asks for it.
					const void *bm = zx::materials::MaterialBrightmap(mat);
					if (bm != NULL && bm != mat) asks.push_back({ bm, 0 });
					made++;
				}
			}
			if (full) std::fill(sources.begin() + from + end, sources.begin() + to, (const void *)NULL);
			// [Doruk-Aksoy] Made while the window's pictures are held, its brightmaps decoded in windows of their own.
			MakeMaterials(asks, times);
		});
	};
	// [Doruk-Aksoy] World textures and placed actors' sprites first, then decals, then what the budget leaves for sprites the spawn closure reaches, those only the players' inventory reaches last.
	const size_t reachedFrom = ComputePrecacheReachedFrom(entries);
	selectEntries(0, reachedFrom);
	makeEntries(0, reachedFrom);
	asks.clear();
	// [rc4l] A decal's graphic as a wall mark asks for it, and as a floor mark does when that differs.
	for (const DecalPrecache &d : ComputePrecacheQueueTakeDecals(g_precache))
	{
		const void *mat = zx::materials::MaterialForTexture(d.texture, true);
		zx::materials::MaterialInfo info;
		if (mat == NULL || !zx::materials::DescribeMaterial(mat, info)) continue;
		if (full || !ComputePrecacheSpend(spent, ComputeMaterialBytes(info.width, info.height, mips), budget)) { skipped++; continue; }
		asks.push_back({ mat, d.translation });
		const int pass = DecalPassTranslation(mat, d.translation, d.redToAlpha);
		if (pass != d.translation) asks.push_back({ mat, pass });
		made++;
	}
	MakeMaterials(asks, times);
	selectEntries(reachedFrom, entries.size());
	makeEntries(reachedFrom, entries.size());
	ZX_COUNT("load/precache_pixels", "ms", times.pixelsNs / 1e6);
	ZX_COUNT("load/precache_create", "ms", times.createNs / 1e6);
	ZX_COUNT("load/precache_send", "ms", times.sendNs / 1e6);
	ZX_COUNT("load/precached_textures", "textures", made);
	KeepResponsive();
	const double ms = (zx::telemetry::NowNs() - started) / 1e6, mb = spent / (1024.0 * 1024.0);
	zx::hwrender::DgReport("vulkan: %d marked textures (%.1f MB) made ahead in %.0f ms (pixels %.0f, create %.0f, send %.0f)\n", made, mb, ms, times.pixelsNs / 1e6, times.createNs / 1e6, times.sendNs / 1e6);
	zx::hwrender::DgReport("vulkan: budget %.0f MB (cl_fua_caching_budget %d, card %llu MB); made/skipped by tier: world %d/%d, placed sprites %d/%d, reached sprites %d/%d, held sprites %d/%d\n",
		budget == SIZE_MAX ? -1.0 : budget / (1024.0 * 1024.0), FUA_CachingBudgetMb(), localMemory >> 20,
		tierWanted[0], tierSkipped[0], tierWanted[1], tierSkipped[1], tierWanted[2], tierSkipped[2], tierWanted[3], tierSkipped[3]);
	zx::hwrender::DgReport("vulkan: precache's longest stretch without a message peek %.0f ms (fua_dg_precache_responsive %d)\n", s_peekLongestNs / 1e6, *fua_dg_precache_responsive ? 1 : 0);
	if (skipped > 0) zx::hwrender::DgReport("vulkan: %d left to load as drawn past the %u MB budget, first:%s\n", skipped, (unsigned)(budget >> 20), skippedNames.GetChars());
}

void ReleaseMaterials()
{
	g_textures.Clear();
	zx::hwrender::ComputeMaterialIndexClear(g_textureIndex);
	zx::hwrender::ComputeMaterialIndexClear(g_twinIndex);
	g_whiteSRV = NULL;
	g_white.Release();
}

void ForgetMaterialTextures(const void *material)
{
	// [Doruk-Aksoy] Entries become empty tombstones rather than leaving the array, since the index holds their positions and no longer leads to these.
	for (int kept : zx::hwrender::ComputeMaterialIndexEraseMaterial(g_textureIndex, material))
	{
		TexEntry &e = g_textures[kept];
		// [Doruk-Aksoy] Its picture's key goes with it, as its base layer may go too; materials sharing its texture keep their own references.
		if (e.twinBase != nullptr && zx::hwrender::ComputeMaterialIndexFind(g_twinIndex, e.twinBase, e.twinSlot) == kept)
			zx::hwrender::ComputeMaterialIndexErase(g_twinIndex, e.twinBase, e.twinSlot);
		e.material = NULL;
		e.twinBase = nullptr;
		e.tex.Release();
		e.srv = NULL;
	}
}

int MaterialCount() { return (int)g_textures.Size(); }

bool MaterialsWithMips()
{
	return zx::hwrender::ComputeMaterialMips(fua_dg_mips, zx::hwrender::ComputeTextureFilter((int)r_texture_filter));
}

void UpdateSpriteCropping()
{
	// [Doruk-Aksoy] A crop is exact only without mips, whose lower levels would blend the cut-away transparent texels in.
	zx::materials::SetSpriteCropping(fua_dg_sprite_crop && !MaterialsWithMips());
}

// [rc4l] Whether this material needs alpha testing. It decides which pipeline draws it, and that
// choice is worth real time: a `discard` in the fragment shader defeats early-Z, so an alpha-tested
// pipeline shades every overdrawn fragment. Sunder MAP10 drew its whole visible wall set through the
// masked pipeline at first and paid 1.78 ms for it.
bool MaterialIsMasked(const void *materialPtr)
{
	return zx::materials::MaterialIsMasked(materialPtr);
}

}} // namespace zx::hwrender

// [rc4l] What the ALPHA of a material looks like by the time it is uploaded.
//
// A cut-out texture that draws as a solid rectangle has lost its alpha somewhere between the lump
// and the sampler, and every stage in between looks fine from outside. This asks the upload's own
// question -- CreateTexBuffer, with the arguments the upload uses -- and counts what came back.
// [Doruk-Aksoy] The cropped sprite materials made so far and what cropping saves, for fua_dg_sprite_crop's A/B.
DIAG_ONLY_CCMD(fua_dg_sprite_crops)
{
	size_t framed = 0, cropped = 0;
	int brightmaps = 0;
	const int count = zx::materials::CroppedSpriteBytes(framed, cropped, brightmaps);
	Printf("sprite crops: %d materials (%d brightmaps), framed %.1f MB, cropped %.1f MB\n", count, brightmaps, framed / (1024.0 * 1024.0), cropped / (1024.0 * 1024.0));
}

// [Doruk-Aksoy] How much of a texture is clear, thin and solid, read from its pixels.
static void ReportTextureAlpha(const char *name)
{
	const void *mat = zx::materials::MaterialForName(name);
	if (mat == NULL) { Printf("no material called %s\n", name); return; }
	int w = 0, h = 0;
	unsigned char *buf = zx::materials::MaterialPixels(mat, 0, w, h);
	if (buf == NULL) { Printf("%s produced no buffer\n", name); return; }
	int zero = 0, low = 0, full = 0;
	const int n = w * h;
	for (int i = 0; i < n; i++)
	{
		const unsigned char a = buf[i * 4 + 3];
		if (a == 0) zero++;
		else if (a < 128) low++;
		else if (a == 255) full++;
	}
	Printf("%s: %dx%d, alpha 0 in %.1f%%, under half in %.1f%%, fully opaque in %.1f%%\n",
		name, w, h, 100.0 * zero / n, 100.0 * low / n, 100.0 * full / n);
	Printf("  isMasked %s, mIsTransparent %d\n",
		zx::materials::MaterialIsMasked(mat) ? "yes" : "no", zx::materials::MaterialTransparency(mat));
	delete[] buf;
}

DIAG_ONLY_CCMD(fua_dg_texalpha)
{
	if (argv.argc() < 2) { Printf("usage: fua_dg_texalpha [texture name]\n"); return; }
	// [Doruk-Aksoy] In the handoff from a tic on its own thread, since it reads the texture's lumps, which only the main thread may.
	const FString name = argv[1];
	zx::handoff::RunOrQueueFor([name] { ReportTextureAlpha(name); });
}

#endif // FUA_DILIGENT
