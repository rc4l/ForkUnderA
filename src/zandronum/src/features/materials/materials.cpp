// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/hwshaders/hwshaders.h"   // [Doruk-Aksoy] TextureUserShader, a texture's shader weighed against its Material maps
#include "features/materials/materials.h"
#include "w_wad.h"   // [rc4l] the special textures' lumps

#include "textures/textures.h"
#include "features/materials/material.h"
#include "features/materials/skyboxtexture.h"   // [rc4l] FSkyBox
#include "features/materials/textureinfo.h"   // [rc4l] gl_GenerateGlobalBrightmapFromColormap
#include "features/materials/computation/texturepixels_compute.h"   // [Doruk-Aksoy] ComputeTextureMasked
#include "features/materials/translationpalette.h"   // [rc4l] FTranslationPalette
#include "r_data/r_translate.h"         // [rc4l] FRemapTable
#include "features/jobs/jobs.h"   // [Doruk-Aksoy] pictures decoded ahead on the loading thread's pool
#include "features/lump-ahead/lumpahead.h"   // [Doruk-Aksoy] their files read on it too
#include "gi.h"   // [Doruk-Aksoy] gameinfo.fua_partialTranslations
#include "v_text.h"   // [Doruk-Aksoy] TEXTCOLOR_RED
#include "c_cvars.h"
#include "features/materials/computation/publishedframe_compute.h"   // [Doruk-Aksoy] the sprite frames published for the lanes
#include "features/jobs/computation/publishedtable_compute.h"
#include <cstddef>
#include <memory>
#include <unordered_set>
#include <utility>
#include <vector>

EXTERN_CVAR(Bool, r_texture_usehires)
EXTERN_CVAR(Int, r_texture_hqresize)
// [Doruk-Aksoy] Off makes every precached material's pixels on the main thread in turn, for timing a level start against.
CVAR(Bool, fua_pooled_pixels, true, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)

namespace zx { namespace materials {

static const FMaterial *Mat(MaterialRef m) { return (const FMaterial *)m; }

// [Doruk-Aksoy] The texture manager's use type as a MaterialUse.
static int UseOf(int useType)
{
	switch (useType)
	{
	case FTexture::TEX_Wall: case FTexture::TEX_Flat: case FTexture::TEX_WallPatch: case FTexture::TEX_Build: return kMaterialUseWorld;
	case FTexture::TEX_Sprite: return kMaterialUseSprite;
	case FTexture::TEX_SkinSprite: case FTexture::TEX_SkinGraphic: return kMaterialUseSkin;
	case FTexture::TEX_MiscPatch: case FTexture::TEX_FontChar: case FTexture::TEX_Autopage: return kMaterialUseGraphic;
	default: return kMaterialUseOther;
	}
}

bool DescribeMaterial(MaterialRef m, MaterialInfo &info)
{
	if (m == NULL || Mat(m)->tex == NULL) return false;
	FTexture *tex = Mat(m)->tex;
	info.name = tex->Name.GetChars();
	info.use = UseOf(tex->UseType);
	info.textureIndex = tex->id.GetIndex();
	// [Doruk-Aksoy] A texture made apart from the manager (a voxel's palette) has an id that is not its own, so nothing may be keyed on it.
	info.registered = TexMan.ByIndex(info.textureIndex) == tex;
	info.width = tex->GetWidth();
	info.height = tex->GetHeight();
	MaterialRenderSize(m, info.renderWidth, info.renderHeight);
	info.materialWidth = Mat(m)->GetWidth();
	info.leftOffset = Mat(m)->GetLeftOffset();
	info.topOffset = Mat(m)->GetTopOffset();
	info.masked = tex->bMasked;
	info.canvas = tex->bHasCanvas;
	info.warp = tex->bWarped;
	info.complex = tex->bComplex;
	info.basePalette = tex->UseBasePalette();
	info.brightmap = tex->gl_info.Brightmap != NULL;
	info.shaderSpeed = tex->gl_info.shaderspeed;
	info.userShader = zx::hwshaders::TextureUserShader(tex);
	return true;
}

MaterialRef MaterialForTextureId(FTextureID id, bool translate)
{
	return FMaterial::ValidateTexture(id, false, translate);
}

FTexture *MaterialTexture(MaterialRef m)
{
	return m != NULL ? Mat(m)->tex : NULL;
}

bool MaterialIsCanvas(MaterialRef m)
{
	return m != NULL && Mat(m)->tex->bHasCanvas;
}

bool MaterialIsFullbright(MaterialRef m)
{
	return m != NULL && Mat(m)->tex->isFullbright();
}

void MaterialRenderSize(MaterialRef m, int &width, int &height)
{
	width = Mat(m)->TextureWidth();
	height = Mat(m)->TextureHeight();
}

static bool g_anySize = false;
static int g_maxTextureSize = 0;

void SetTextureLimits(bool anySize, int maxSize)
{
	g_anySize = anySize;
	g_maxTextureSize = maxSize;
}

void MaterialStoredSize(MaterialRef m, int &width, int &height)
{
	width = ComputeStoredDimension(Mat(m)->GetWidth(), g_maxTextureSize);
	height = ComputeStoredDimension(Mat(m)->GetHeight(), g_maxTextureSize);
}

void MaterialTexCoordInfo(MaterialRef m, FTexCoordInfo *tci, fixed_t xscale, fixed_t yscale)
{
	Mat(m)->GetTexCoordInfo(tci, xscale, yscale);
}

void AssumeBackendTextures(int maxTextureSize)
{
	SetTextureLimits(true, maxTextureSize > 0 ? maxTextureSize : g_maxTextureSize);
}

void GenerateGlobalBrightmap()
{
	gl_GenerateGlobalBrightmapFromColormap();
}

FNativePalette *CreateTranslationPalette(FRemapTable *remap)
{
	return FTranslationPalette::CreatePalette(remap);
}

static std::unique_ptr<ReferencePalette> s_translationReference;

void LoadTranslationReference()
{
	s_translationReference.reset();
	const FString &name = gameinfo.fua_translationPalette;
	if (!gameinfo.fua_partialTranslations || name.IsEmpty()) return;
	const int lump = Wads.CheckNumForFullName(name, true);
	if (lump < 0 || Wads.LumpLength(lump) < 768)
	{
		Printf(TEXTCOLOR_RED "fua_translationpalette: \"%s\" is no palette lump of 768 bytes, so translations read the loaded palette\n", name.GetChars());
		return;
	}
	FMemLump data = Wads.ReadLump(lump);
	std::unique_ptr<ReferencePalette> ref(new ReferencePalette);
	ComputeReferencePalette((const unsigned char *)data.GetMem(), *ref);
	s_translationReference = std::move(ref);
}

const ReferencePalette *GetTranslationReference()
{
	return s_translationReference.get();
}

bool SkyBoxFacesOf(FTexture *tex, SkyBoxFaces &out)
{
	if (tex == NULL || !tex->gl_info.bSkybox) return false;
	const FSkyBox *sb = static_cast<const FSkyBox *>(tex);
	for (int i = 0; i < 6; i++) out.faces[i] = sb->faces[i];
	out.flipTop = sb->fliptop;
	return true;
}

static unsigned g_texturesFlushed = 0;
// [Doruk-Aksoy] Sprite frames the main thread resolved, for lanes that may not touch a texture or material while it makes them; never destroyed, since materials freed at exit forget theirs.
struct PublishedFrame
{
	MaterialRef material;
	SpriteFrameInfo info;
};
static zx::jobs::PublishedTable<PublishedFrame> &Published()
{
	static zx::jobs::PublishedTable<PublishedFrame> *const table = new zx::jobs::PublishedTable<PublishedFrame>;
	return *table;
}

void ReservePublishedFrames(int textures) { Published().Reserve(ComputePublishedSlots(textures)); }

void PublishSpriteFrame(int texture, bool expand, MaterialRef m, const SpriteFrameInfo &info)
{
	const int slot = ComputePublishedSlot(texture, expand, Published().Slots());
	PublishedFrame was;
	if (slot < 0 || m == NULL || (Published().Read(slot, was) && was.material == m)) return;
	Published().Publish(slot, PublishedFrame{ m, info });
}

bool PublishedSpriteFrame(int texture, bool expand, MaterialRef &m, SpriteFrameInfo &info)
{
	PublishedFrame p;
	if (!Published().Read(ComputePublishedSlot(texture, expand, Published().Slots()), p)) return false;
	m = p.material;
	info = p.info;
	return true;
}

void NoteTexturesFlushed()
{
	g_texturesFlushed++;
	Published().Clear();
}
unsigned TexturesFlushed() { return g_texturesFlushed; }

static MaterialGoneHook g_materialGone = NULL;
void SetMaterialGoneHook(MaterialGoneHook hook) { g_materialGone = hook; }
void NoteMaterialGone(MaterialRef m)
{
	Published().Forget([m](const PublishedFrame &p) { return p.material == m; });
	if (g_materialGone != NULL) g_materialGone(m);
}

bool MaterialTransparent(MaterialRef m)
{
	return m != NULL && Mat(m)->GetTransparent();
}

// [rc4l] glstuff's particle and mirror pictures, which FGLRenderer::Initialize created for itself before.
static FTexture *g_special[4] = { NULL, NULL, NULL, NULL };
static bool g_specialLoaded = false;

static void LoadSpecialTextures()
{
	if (g_specialLoaded) return;
	g_specialLoaded = true;
	// [Doruk-Aksoy] glsquare.png is plain white, so a square particle shows its own colour as UZDoom's untextured one does.
	static const char *names[4] = { "glstuff/glsquare.png", "glstuff/glpart2.png", "glstuff/glpart.png", "glstuff/mirror.png" };
	for (int i = 0; i < 4; i++) g_special[i] = FTexture::CreateTexture(Wads.GetNumForFullName(names[i]), FTexture::TEX_MiscPatch);
}

FTexture *ParticleTexture(int style)
{
	LoadSpecialTextures();
	return (style >= 0 && style <= 2) ? g_special[style] : NULL;
}

FTexture *MirrorSheenTexture()
{
	LoadSpecialTextures();
	return g_special[3];
}

MaterialRef MaterialForTexture(const void *texture, bool expand)
{
	return texture ? FMaterial::ValidateTexture((FTexture *)texture, expand) : NULL;
}

bool MaterialIfMade(const void *texture, bool expand, MaterialRef &out)
{
	FTexture *tex = (FTexture *)texture;
	out = NULL;
	if (tex == NULL || tex->UseType == FTexture::TEX_Null) return true;
	out = FMaterial::Existing(tex, expand);
	return out != NULL;
}

bool MaterialSpriteFrame(MaterialRef m, SpriteFrameInfo &info)
{
	if (m == NULL || Mat(m)->tex == NULL) return false;
	FMaterial *mat = (FMaterial *)m;
	FloatRect r;
	mat->GetSpriteRect(&r);
	info.left = r.left; info.top = r.top; info.width = r.width; info.height = r.height;
	// [rc4l] Trimming needs non-power-of-two textures, as GLSprite::Process checks.
	if (g_anySize)
	{
		info.ul = mat->GetSpriteUL(); info.ur = mat->GetSpriteUR();
		info.vt = mat->GetSpriteVT(); info.vb = mat->GetSpriteVB();
	}
	else
	{
		info.ul = mat->GetUL(); info.ur = mat->GetUR();
		info.vt = mat->GetVT(); info.vb = mat->GetVB();
	}
	info.disableFullbright = mat->tex->gl_info.bDisableFullbright;
	info.transparent = mat->GetTransparent();
	return true;
}

MaterialRef MaterialForTextureIndex(int index)
{
	return FMaterial::ValidateTexture(TexMan.ByIndex(index), false);
}

MaterialRef MaterialForName(const char *name)
{
	const FTextureID id = TexMan.CheckForTexture(name, FTexture::TEX_Any);
	return id.isValid() ? FMaterial::ValidateTexture(id, false, true) : NULL;
}

MaterialRef MaterialCurrentFrame(MaterialRef m)
{
	if (m == NULL || Mat(m)->tex == NULL) return m;
	return MaterialShowing(Mat(m)->tex);
}

MaterialRef MaterialShowing(const void *texture)
{
	return texture ? FMaterial::ValidateTexture(((FTexture *)texture)->id, false, true) : NULL;
}

const char *MaterialName(MaterialRef m)
{
	return (m != NULL && Mat(m)->tex != NULL && Mat(m)->tex->Name.IsNotEmpty()) ? Mat(m)->tex->Name.GetChars() : "?";
}

bool MaterialHasBrightmap(MaterialRef m)
{
	return m != NULL && Mat(m)->tex != NULL && Mat(m)->tex->gl_info.Brightmap != NULL;
}

bool MaterialShading(MaterialRef m, int &warp, int &userShader, float &shaderSpeed)
{
	if (m == NULL || Mat(m)->tex == NULL) return false;
	const FTexture *tex = Mat(m)->tex;
	warp = tex->bWarped;
	userShader = zx::hwshaders::TextureUserShader(tex);
	shaderSpeed = tex->gl_info.shaderspeed;
	return true;
}

MaterialRef MaterialBrightmap(MaterialRef m)
{
	if (m == NULL || Mat(m)->tex == NULL || Mat(m)->tex->gl_info.Brightmap == NULL) return NULL;
	return FMaterial::ValidateTexture(Mat(m)->tex->gl_info.Brightmap, false);
}

MaterialRef MaterialLayer(MaterialRef m, int layer)
{
	if (m == NULL || Mat(m)->tex == NULL) return NULL;
	FTexture *tex = zx::hwshaders::LayerTexture(Mat(m)->tex, layer);
	return tex != NULL ? FMaterial::ValidateTexture(tex, false) : NULL;
}

bool MaterialHasLayers(MaterialRef m)
{
	return m != NULL && Mat(m)->tex != NULL && zx::hwshaders::HasLayers(Mat(m)->tex);
}

MaterialRef ActorMaterialLayer(int actorMaterial, int i)
{
	FTexture *tex = zx::hwshaders::ActorMaterialTexture(actorMaterial, i);
	return tex != NULL ? FMaterial::ValidateTexture(tex, false) : NULL;
}

unsigned MaterialSpecularWord(MaterialRef m)
{
	return (m != NULL && Mat(m)->tex != NULL) ? zx::hwshaders::SpecularWord(Mat(m)->tex) : 0u;
}

bool MaterialIsMasked(MaterialRef m) { return m != NULL && ((FMaterial *)m)->isMasked(); }

int MaterialTransparency(MaterialRef m)
{
	return (m != NULL && Mat(m)->tex != NULL) ? (int)Mat(m)->tex->gl_info.mIsTransparent : -1;
}

int MaterialTranslation(int translation)
{
	// [rc4l] As GL's BindPixels does: negative is already a FTranslationPalette index, positive a game translation to look up.
	return translation <= 0 ? -translation : FTranslationPalette::GetInternalTranslation(translation);
}

int MaterialRemapIndex(const void *remap)
{
	const FRemapTable *table = (const FRemapTable *)remap;
	if (table == NULL || table->Inactive) return 0;
	FTranslationPalette *pal = static_cast<FTranslationPalette *>(const_cast<FRemapTable *>(table)->GetNative());
	return pal != NULL ? pal->GetIndex() : 0;
}

bool MaterialCorners(MaterialRef m, float &ul, float &vt, float &ur, float &vb)
{
	if (m == NULL) return false;
	const FMaterial *mat = (const FMaterial *)m;
	ul = mat->GetUL(); vt = mat->GetVT(); ur = mat->GetUR(); vb = mat->GetVB();
	return true;
}

unsigned char *MaterialPixels(MaterialRef m, int translation, int &width, int &height)
{
	width = height = 0;
	if (m == NULL) return NULL;
	FMaterial *mat = (FMaterial *)m;
	// [rc4l] A sprite's material is GL's framed one, a transparent texel round the picture that its sprite UVs and size count in, so its pixels come framed too; any other material has no frame to add.
	unsigned char *buf = mat->CreateTexBuffer(translation, width, height, true, true);
	if (buf == NULL || width <= 0 || height <= 0)
	{
		delete[] buf;
		return NULL;
	}
	// [rc4l] GL's ProcessData: a see-through texture's edge texels take an opaque neighbour's colour, which a wall GL draws unmasked shows and filtering blends in.
	// [Doruk-Aksoy] It also drops the masked flag of a texture with no hole, which lets a 3D floor's face take decals as UZDoom's does.
	mat->tex->bMasked = ComputeTextureMasked(mat->tex->bMasked, mat->tex->bHasCanvas, buf, width, height);
	return buf;
}

// [Doruk-Aksoy] The hires lookups the asks' first copies would make, searched on the calling thread's pool and kept here in order.
static void LookUpHiresAhead(const PixelsAsk *asks, size_t count)
{
	std::vector<FTexturePixels *> bases;
	std::vector<FTexture *> of;
	std::unordered_set<FTexturePixels *> seen;
	for (size_t i = 0; i < count; i++)
	{
		FMaterial *mat = (FMaterial *)asks[i].material;
		FTexturePixels *base = mat != NULL ? mat->GetBaseLayer() : NULL;
		if (base == NULL || !base->NeedsHiresLookup() || !seen.insert(base).second) continue;
		bases.push_back(base);
		of.push_back(mat->tex);
	}
	if (bases.empty()) return;
	HiresFolders folders;
	for (FTexture *tex : of) PrepareHiresLookup(tex, folders);
	std::vector<FTexturePixels::HiresFind> found(bases.size());
	auto look = [&](int k, int) { found[k] = FTexturePixels::LookUpHires(of[k], &folders); };
	zx::jobs::ParallelForHere((int)bases.size(), look);
	for (size_t k = 0; k < bases.size(); k++) bases[k]->TakeHires(found[k]);
}

void MaterialPixelsMany(PixelsAsk *asks, size_t count)
{
	if (r_texture_usehires && fua_pooled_pixels) LookUpHiresAhead(asks, count);
	// [Doruk-Aksoy] The upscaler's tables made here, so pooled copies only read them.
	if (r_texture_hqresize != 0 && fua_pooled_pixels) gl_PrepareUpsampling();
	std::unique_ptr<bool[]> beside(new bool[count]);
	std::vector<const void *> keys(2 * count, NULL);
	for (size_t i = 0; i < count; i++)
	{
		FMaterial *mat = (FMaterial *)asks[i].material;
		FTexturePixels *base = mat != NULL ? mat->GetBaseLayer() : NULL;
		beside[i] = false;
		if (base == NULL) continue;
		// [Doruk-Aksoy] The hires lookup a first copy makes is made here, so no pooled copy makes it.
		const bool hires = r_texture_usehires && base->FindHires(mat->tex);
		beside[i] = fua_pooled_pixels && ComputeCopiesBeside(base->tex->bComplex, asks[i].translation, base->tex->DecodedAhead(), hires);
		keys[2 * i] = base->tex;
		keys[2 * i + 1] = mat->tex;
	}
	const std::vector<bool> pooled = ComputePooledCopies(beside.get(), keys.data(), count);
	std::vector<size_t> onPool;
	for (size_t i = 0; i < count; i++)
		if (pooled[i]) onPool.push_back(i);
	auto copy = [&](int k, int) {
		PixelsAsk &a = asks[onPool[k]];
		a.pixels = MaterialPixels(a.material, a.translation, a.width, a.height);
	};
	zx::jobs::ParallelForHere((int)onPool.size(), copy);
	for (size_t i = 0; i < count; i++)
		if (!pooled[i]) asks[i].pixels = MaterialPixels(asks[i].material, asks[i].translation, asks[i].width, asks[i].height);
}

const void *TexturePixelSource(const void *texture, bool expand)
{
	return texture != NULL ? FMaterial::PixelSource((FTexture *)texture, expand) : NULL;
}

const void *MaterialPixelSource(MaterialRef m)
{
	return m != NULL && Mat(m)->GetBaseLayer() != NULL ? Mat(m)->GetBaseLayer()->tex : NULL;
}

// [Doruk-Aksoy] The textures each open DecodeTexturesAhead read, the innermost last, until DropTexturesAhead frees its window's.
static std::vector<std::vector<FTexture *>> s_ahead;

size_t DecodeTexturesAhead(const void *const *textures, const int *translations, size_t count, size_t budget)
{
	s_ahead.emplace_back();
	std::vector<FTexture *> &held = s_ahead.back();
	std::vector<size_t> bytes(count, 0);
	for (size_t i = 0; i < count; i++)
	{
		FTexture *tex = (FTexture *)textures[i];
		if (tex != NULL) bytes[i] = (size_t)tex->GetWidth() * tex->GetHeight() * 4;
	}
	const size_t window = ComputeDecodeWindow(bytes.data(), count, budget);
	std::vector<FTexture *> reads;
	for (size_t i = 0; i < window; i++)
	{
		FTexture *tex = (FTexture *)textures[i];
		if (tex == NULL) continue;
		const bool luminance = FTranslationPalette::GetLuminanceTable(translations[i]) != NULL;
		const bool partial = ComputeUsesPartialTranslation(gameinfo.fua_partialTranslations, tex->bComplex, tex->UseBasePalette(), translations[i]);
		if (!ComputeReadsTrueColor(tex->bComplex, translations[i], luminance) && !partial) continue;
		reads.push_back(tex);
	}
	// [Doruk-Aksoy] features/lump-ahead: their lumps read on the pool too, a file the pool cannot read read here as before.
	std::vector<int> lumps(reads.size());
	for (size_t i = 0; i < reads.size(); i++) lumps[i] = reads[i]->ReadAheadLump();
	std::vector<zx::lumpahead::LumpBytes> files;
	zx::lumpahead::ReadLumpsAhead(lumps.data(), lumps.size(), -1, files);
	for (size_t i = 0; i < reads.size(); i++)
		if (reads[i]->ReadAhead(files[i].read ? &files[i].bytes : NULL)) held.push_back(reads[i]);
	auto decode = [&held](int i, int) { held[i]->DecodeAhead(); };
	zx::jobs::ParallelForHere((int)held.size(), decode);
	return window;
}

void DropTexturesAhead()
{
	if (s_ahead.empty()) return;
	for (FTexture *tex : s_ahead.back()) tex->DropAhead();
	s_ahead.pop_back();
}

}} // namespace zx::materials
