// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Materials for a renderer that must not know GL's FMaterial: a texture's identity, its current frame, brightmap and pixels.

#ifndef ZX_MATERIALS_H
#define ZX_MATERIALS_H

class FTexture;
struct FTexCoordInfo;
class FNativePalette;
struct FRemapTable;
#include "textures/textures.h"   // [rc4l] FTextureID
#include <cstddef>

namespace zx { namespace materials {

// [rc4l] A material's identity, stable for the level and compared by address; only this module looks inside it.
typedef const void *MaterialRef;

// [rc4l] What a renderer asks of a material besides its pixels.
// [Doruk-Aksoy] What a texture is for: a wall or flat, a sprite frame, a skin, a graphic (HUD pictures, and model skins under Graphics/), or anything else.
enum MaterialUse { kMaterialUseWorld, kMaterialUseSprite, kMaterialUseSkin, kMaterialUseGraphic, kMaterialUseOther };

struct MaterialInfo
{
	const char *name;
	int   use;            // [Doruk-Aksoy] a MaterialUse
	int   textureIndex;   // [rc4l] its index in the texture manager, which ANIMDEFS frames are numbered by
	bool  registered;     // [Doruk-Aksoy] the manager holds this texture at textureIndex, which a texture made apart from it (a voxel's palette) does not
	int   width, height;
	int   renderWidth, renderHeight;   // [rc4l] the size GL draws it at, after scaling and trimming
	int   materialWidth;               // [rc4l] its width in texels as a u is measured, border included
	int   leftOffset, topOffset;       // [rc4l] its offsets in render units, as a decal hangs it
	bool  masked;         // [rc4l] has see-through texels
	bool  canvas;         // [rc4l] a camera texture, drawn every frame rather than loaded
	int   warp;           // [rc4l] ANIMDEFS warp: 0 none, 1 warp, 2 warp2
	bool  complex;
	bool  basePalette;    // [rc4l] drawn in the base palette, which decals use as an alpha mask
	bool  brightmap;      // [rc4l] has a brightmap (GLDEFS, or the default one GZDoom makes)
	float shaderSpeed;    // [rc4l] GLDEFS speed for a warp or a hardware shader
	int   userShader;     // [rc4l] its GLDEFS HardwareShader (features/hwshaders), -1 for none
	bool  cropped;        // [Doruk-Aksoy] a sprite's material whose texture holds only its crop
};

// [rc4l] Fill `info`; false when there is no material or it has no texture.
bool DescribeMaterial(MaterialRef m, MaterialInfo &info);

// [rc4l] The material for an engine texture (an FTexture), expanded with the border a face sprite is drawn with when asked, or for an index into the texture manager.
MaterialRef MaterialForTexture(const void *texture, bool expand = false);
// [rc4l] MaterialForTexture without making one, so a worker thread may ask: false when the material is not made yet, true with `out` the material or NULL for a texture that has none.
bool MaterialIfMade(const void *texture, bool expand, MaterialRef &out);

// [Doruk-Aksoy] Whether face and weapon sprites take materials whose textures hold only what their quads show, which the backend allows while no mip chain would tell them apart.
void SetSpriteCropping(bool allowed);
// [Doruk-Aksoy] The material a face or weapon sprite of texture draws with: cropped when allowed and it applies, else MaterialForTexture's framed one.
MaterialRef MaterialForSprite(const void *texture);
// [Doruk-Aksoy] MaterialForSprite without making one, as MaterialIfMade.
bool MaterialIfMadeSprite(const void *texture, MaterialRef &out);
// [Doruk-Aksoy] True with texture's cropped sprite in out when one was made, whether or not cropping is allowed now.
bool MaterialIfMadeCropped(const void *texture, MaterialRef &out);

// [Doruk-Aksoy] The square (0, plain white), round (1) and smooth (2) particle pictures r_particles_style picks, NULL for any other style; loaded once and kept.
FTexture *ParticleTexture(int style);

// [rc4l] The sheen a mirror is drawn with (r_mirror_envmap); loaded once and kept.
FTexture *MirrorSheenTexture();
MaterialRef MaterialForTextureIndex(int index);
// [rc4l] The material a texture name looks up to, through animation and switch translation.
MaterialRef MaterialForName(const char *name);

// [rc4l] The frame an animated material shows now, or the material itself when it does not animate.
MaterialRef MaterialCurrentFrame(MaterialRef m);
// [rc4l] The material an engine texture shows now, through its animation.
MaterialRef MaterialShowing(const void *texture);

// [rc4l] The texture's name, "?" when there is none, for reports.
const char *MaterialName(MaterialRef m);
// [Doruk-Aksoy] An engine texture's name, "?" when there is none, for reports.
const char *TextureName(const void *texture);

// [rc4l] Whether the material has partly see-through texels, which send a two-sided middle to GL's translucent pass; the first ask decodes the picture, so only the main thread asks.
bool MaterialTransparent(MaterialRef m);

// [rc4l] Every material's pixels were thrown away (FMaterial::FlushAll, as hqresize, hires or the texture format changing does); TexturesFlushed counts how often, so a renderer holding its own copies knows to drop them.
void NoteTexturesFlushed();
unsigned TexturesFlushed();

// [Doruk-Aksoy] Called from a material's destructor so a renderer that keys its copies by the material's address drops them before a new material can take that address.
typedef void (*MaterialGoneHook)(MaterialRef m);
void SetMaterialGoneHook(MaterialGoneHook hook);
void NoteMaterialGone(MaterialRef m);

// [rc4l] The material a texture id is drawn with on a wall or flat (no border, through animation and switches unless `translate` is off), NULL for none.
MaterialRef MaterialForTextureId(FTextureID id, bool translate = true);
// [rc4l] The engine texture a material draws, NULL for none.
FTexture *MaterialTexture(MaterialRef m);
// [rc4l] Whether a material is a camera texture, and whether it is drawn fullbright; false for none.
bool MaterialIsCanvas(MaterialRef m);
bool MaterialIsFullbright(MaterialRef m);
// [rc4l] The size GL draws a material at, and the size of the texture it lives in, which a canvas rounds to the hardware's rule.
void MaterialRenderSize(MaterialRef m, int &width, int &height);
void MaterialStoredSize(MaterialRef m, int &width, int &height);
// [rc4l] How a wall's texture coordinates scale and offset on the material at a sidedef's scale, as FMaterial::GetTexCoordInfo works them out.
void MaterialTexCoordInfo(MaterialRef m, FTexCoordInfo *tci, fixed_t xscale, fixed_t yscale);

// [rc4l] What the device textures are made for holds: whether a side may be any size, and the largest side (0 for no limit); GL sets them from its context.
void SetTextureLimits(bool anySize, int maxSize);
// [rc4l] Set up the texture system for a launch with no GL context: what gl_LoadExtensions would find on any card the backend runs on, and its largest texture.
void AssumeBackendTextures(int maxTextureSize);
// [rc4l] The brightmap colormap textures are made against, again after the palette loads.
void GenerateGlobalBrightmap();
// [rc4l] A translation's palette as the texture system keeps it.
FNativePalette *CreateTranslationPalette(FRemapTable *remap);

// [rc4l] A GLDEFS sky box's faces (front, right, back, left, top, bottom; with three, one wrapped wall then top and bottom) and whether its top is flipped.
struct SkyBoxFaces { FTexture *faces[6]; bool flipTop; };
// [rc4l] The sky box `tex` is, false when it is an ordinary texture.
bool SkyBoxFacesOf(FTexture *tex, SkyBoxFaces &out);

// [rc4l] The material's brightmap, NULL when it has none.
MaterialRef MaterialBrightmap(MaterialRef m);
// [Doruk-Aksoy] Whether the material has a brightmap, as DescribeMaterial's brightmap says, without describing the rest.
bool MaterialHasBrightmap(MaterialRef m);
// [Doruk-Aksoy] The material a GLDEFS layer of m reads (features/hwshaders MaterialLayer), NULL for none, and whether m has any.
MaterialRef MaterialLayer(MaterialRef m, int layer);
bool MaterialHasLayers(MaterialRef m);
// [Doruk-Aksoy] The material of fua_Material actorMaterial's i-th Texture line (features/hwshaders ActorMaterialTexture), NULL for none.
MaterialRef ActorMaterialLayer(int actorMaterial, int i);
// [Doruk-Aksoy] m's GLDEFS glossiness and specular level as a layer row's spare entry carries them (features/hwrender ComputeSpecularWord), 0 for UZDoom's defaults.
unsigned MaterialSpecularWord(MaterialRef m);
// [Doruk-Aksoy] DescribeMaterial's warp, userShader and shaderSpeed alone, which every piece's record reads each frame; false, leaving them, when it would be.
bool MaterialShading(MaterialRef m, int &warp, int &userShader, float &shaderSpeed);

// [rc4l] What a sprite frame is drawn with: its rectangle about the actor's origin and the texture coordinates of its trimmed edges.
struct SpriteFrameInfo
{
	float left, top, width, height;
	float ul, ur, vt, vb;
	bool  disableFullbright;   // [rc4l] GLDEFS turns the actor's fullbright off for this frame
	bool  transparent;         // [rc4l] it has translucent texels, so it is blended rather than alpha-tested
};
bool MaterialSpriteFrame(MaterialRef m, SpriteFrameInfo &info);
// [Doruk-Aksoy] Room to publish the sprite frames of `textures` textures; on the main thread while no lane reads them.
void ReservePublishedFrames(int textures);
// [Doruk-Aksoy] A sprite frame the main thread resolved for texture index `texture`, published for PublishedSpriteFrame; on the main thread only.
void PublishSpriteFrame(int texture, bool expand, MaterialRef m, const SpriteFrameInfo &info);
// [Doruk-Aksoy] The sprite frame published for a texture, from any thread, which never reads the texture or the material: false when none is.
bool PublishedSpriteFrame(int texture, bool expand, MaterialRef &m, SpriteFrameInfo &info);

// [rc4l] Whether GL draws it alpha-tested, which a texture with a mask can still avoid.
bool MaterialIsMasked(MaterialRef m);

// [rc4l] The texture's own transparency as GL measured it, for a diagnostic.
int MaterialTransparency(MaterialRef m);

// [rc4l] A translation in either convention (a negated palette index, or an actor's game translation) as the palette index pixels are made under.
int MaterialTranslation(int translation);

// [rc4l] An engine remap table (FRemapTable) as the palette index pixels are made under, 0 for none or an inactive one.
int MaterialRemapIndex(const void *remap);

// [rc4l] The texture coordinates of the material's corners, as a 2D draw spans them; false, and nothing written, without a material.
bool MaterialCorners(MaterialRef m, float &ul, float &vt, float &ur, float &vb);

// [rc4l] RGBA pixels under a palette index from MaterialTranslation, edge-smoothed where GL's upload smooths them; the caller deletes[] them, NULL when there are none.
// [Doruk-Aksoy] smoothed, when given, says whether the edges were smoothed, which with the base layer and translation decides the pixels.
unsigned char *MaterialPixels(MaterialRef m, int translation, int &width, int &height, bool *smoothed = NULL);

// [Doruk-Aksoy] The base layer m's pixels are copied from, whether its texture's masked flag would smooth their edges now, and whether m keeps only its sprite's crop of them; false for a material without one.
bool MaterialPixelOrigin(MaterialRef m, const void *&base, bool &smooths, bool &cropped);

// [Doruk-Aksoy] The size of m's texture before any hires or upscaled picture: its crop for a cropped sprite, else the material's.
void MaterialTextureSize(MaterialRef m, int &width, int &height);
// [Doruk-Aksoy] How many cropped sprite materials are made, brightmaps cut to their sprites' crops among them, with the bytes their framed canvases would take and their crops take, untranslated and without mips.
int CroppedSpriteBytes(size_t &framedBytes, size_t &croppedBytes, int &brightmaps);

// [Doruk-Aksoy] m's texture's masked flag, which MaterialPixels updates, for a material that takes another's texture instead of copying pixels.
bool MaterialTextureMasked(MaterialRef m);
void SetMaterialTextureMasked(MaterialRef m, bool masked);

// [Doruk-Aksoy] One material's pixels under a translation from MaterialTranslation, as MaterialPixelsMany makes them.
struct PixelsAsk
{
	MaterialRef material = NULL;
	int translation = 0;
	unsigned char *pixels = NULL;
	int width = 0, height = 0;
	bool smoothed = false;   // [Doruk-Aksoy] as MaterialPixels reports it
};

// [Doruk-Aksoy] Each ask's pixels as MaterialPixels makes them in turn, those of pictures DecodeTexturesAhead decoded made on the calling thread's pool.
void MaterialPixelsMany(PixelsAsk *asks, size_t count);

// [Doruk-Aksoy] The trims the framed sprite materials of textures (FTexture pointers, NULL skipped) will take, found on the calling thread's pool for pictures DecodeTexturesAhead decoded, so making those materials builds no picture.
void TrimSpritesAhead(const void *const *textures, size_t count);

// [Doruk-Aksoy] The texture whose pixels a material of texture would copy, as FMaterial picks it; NULL for none.
const void *TexturePixelSource(const void *texture, bool expand);

// [Doruk-Aksoy] The texture whose pixels MaterialPixels copies for m; NULL for none.
const void *MaterialPixelSource(MaterialRef m);

// [Doruk-Aksoy] From the start of textures (FTexture pointers, NULL skipped), as many as fit budget bytes of distinct pictures (a composite's parts, each once) have them read here and decoded on the calling thread's pool for their true-colour copies under that translation until the matching DropTexturesAhead, a picture an open window holds already left as it is; returns how many, at least one when count is not 0.
size_t DecodeTexturesAhead(const void *const *textures, const int *translations, size_t count, size_t budget);

// [Doruk-Aksoy] Frees what the innermost open DecodeTexturesAhead decoded.
void DropTexturesAhead();

// [Doruk-Aksoy] body(begin, end) for each window of [0, count) whose textures are decoded ahead before it runs and dropped after.
template <class F> void ForEachWindowDecodedAhead(const void *const *textures, const int *translations, size_t count, size_t budget, F &&body)
{
	for (size_t i = 0; i < count;)
	{
		const size_t window = DecodeTexturesAhead(textures + i, translations + i, count - i, budget);
		body(i, i + window);
		i += window;
		DropTexturesAhead();
	}
}

// [Doruk-Aksoy] body(i) for each i in [0, count), as ForEachWindowDecodedAhead's windows hold them.
template <class F> void ForEachDecodedAhead(const void *const *textures, const int *translations, size_t count, size_t budget, F &&body)
{
	ForEachWindowDecodedAhead(textures, translations, count, budget, [&](size_t begin, size_t end) {
		for (size_t i = begin; i < end; i++) body(i);
	});
}

struct ReferencePalette;

// [Doruk-Aksoy] Reads the palette lump GAMEINFO's fua_translationpalette names, once MAPINFO is read, or forgets the last one.
void LoadTranslationReference();

// [Doruk-Aksoy] The palette a partial translation matches true-colour texels against, or null for the loaded one.
const ReferencePalette *GetTranslationReference();

}} // namespace zx::materials

#endif // ZX_MATERIALS_H
