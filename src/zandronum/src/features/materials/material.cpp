/*
** material.cpp
** 
**---------------------------------------------------------------------------
** Copyright 2004-2009 Christoph Oelckers
** All rights reserved.
**
** Redistribution and use in source and binary forms, with or without
** modification, are permitted provided that the following conditions
** are met:
**
** 1. Redistributions of source code must retain the above copyright
**    notice, this list of conditions and the following disclaimer.
** 2. Redistributions in binary form must reproduce the above copyright
**    notice, this list of conditions and the following disclaimer in the
**    documentation and/or other materials provided with the distribution.
** 3. The name of the author may not be used to endorse or promote products
**    derived from this software without specific prior written permission.
** 4. When not used as part of GZDoom or a GZDoom derivative, this code will be
**    covered by the terms of the GNU Lesser General Public License as published
**    by the Free Software Foundation; either version 2.1 of the License, or (at
**    your option) any later version.
**
** THIS SOFTWARE IS PROVIDED BY THE AUTHOR ``AS IS'' AND ANY EXPRESS OR
** IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
** OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
** IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR ANY DIRECT, INDIRECT,
** INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT
** NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
** DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
** THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
** (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
** THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
**---------------------------------------------------------------------------
**
*/

// [rc4l] GL's FMaterial and the CPU half of its FGLTexture, moved from gl/textures/gl_material.cpp; GL's binding of them stays there.

#include <cstddef>
#include <cstdint>
#include <vector>
#include "w_wad.h"
#include "templates.h"
#include "c_cvars.h"
#include "features/materials/material.h"
#include "features/materials/materials.h"   // [rc4l] NoteTexturesFlushed
#include "features/materials/textureinfo.h"   // [rc4l] hires lookup, upsampling
#include "features/materials/texturebitmap.h"
#include "features/materials/translationpalette.h"   // [Doruk-Aksoy] a truecolor font colour's brightness table
#include "features/hwshaders/computation/hwshader_compute.h"   // [rc4l] kFirstUserShader
#include "features/truecolorfont/computation/truecolorfont_compute.h"
#include "features/materials/computation/texturepixels_compute.h"   // [Doruk-Aksoy] fua_partialtranslations
#include "features/sprite-offsets/computation/sprofs_compute.h"   // [Doruk-Aksoy] SPROFS offsets under r_spriteadjust
#include "gi.h"
#include "v_palette.h"   // [Doruk-Aksoy] GPalette, the loaded palette a translation is built on
#include "features/telemetry/telemetry.h"   // [Doruk-Aksoy] ZX_ZONE

EXTERN_CVAR(Bool, r_texture_usehires)
EXTERN_CVAR(Int, r_spriteadjust)

using zx::hwshaders::kFirstUserShader;

//===========================================================================
//
// Constructor
//
//===========================================================================
FTexturePixels::FTexturePixels(FTexture * tx, bool expandpatches)
{
	assert(tx->gl_info.SystemTexture[expandpatches] == NULL);
	tex = tx;

	mHwTexture = NULL;
	HiresLump = -1;
	hirestexture = NULL;
	bHasColorkey = false;
	bIsTransparent = -1;
	bExpandFlag = expandpatches;
	tex->gl_info.SystemTexture[expandpatches] = this;
}

//===========================================================================
//
// Destructor
//
//===========================================================================

FTexturePixels::~FTexturePixels()
{
	Clean(true);
	if (hirestexture) delete hirestexture;
}

//==========================================================================
//
// Checks for the presence of a hires texture replacement and loads it
//
//==========================================================================
bool FTexturePixels::FindHires(FTexture *tex)
{
	if (bExpandFlag) return false;	// doesn't work for expanded textures

	if (HiresLump==-1) TakeHires(LookUpHires(tex));
	return hirestexture != NULL;
}

FTexturePixels::HiresFind FTexturePixels::LookUpHires(FTexture *tex, const HiresFolders *folders)
{
	HiresFind found;
	found.lump = CheckDDPK3(tex);
	if (found.lump < 0) found.external = FindExternalFile(tex, found.colorkey, folders);
	return found;
}

void FTexturePixels::TakeHires(const HiresFind &found)
{
	bHasColorkey = found.colorkey;
	HiresLump = found.lump >= 0 ? found.lump : found.external.IsEmpty() ? -3 : Wads.AddExternalFile(found.external);
	if (HiresLump >= 0) hirestexture = FTexture::CreateTexture(HiresLump, FTexture::TEX_Any);
}

unsigned char *FTexturePixels::LoadHiresTexture(FTexture *tex, int *width, int *height)
{
	if (FindHires(tex))
	{
		int w=hirestexture->GetWidth();
		int h=hirestexture->GetHeight();

		unsigned char * buffer=new unsigned char[w*(h+1)*4];
		memset(buffer, 0, w * (h+1) * 4);

		FTextureBitmap bmp(buffer, w*4, w, h);

		int trans = hirestexture->CopyTrueColorPixels(&bmp, 0, 0);
		hirestexture->CheckTrans(buffer, w*h, trans);
		bIsTransparent = hirestexture->gl_info.mIsTransparent;

		if (bHasColorkey)
		{
			// This is a crappy Doomsday color keyed image
			// We have to remove the key manually. :(
			DWORD * dwdata=(DWORD*)buffer;
			for (int i=(w*h);i>0;i--)
			{
				if (dwdata[i]==0xffffff00 || dwdata[i]==0xffff00ff) dwdata[i]=0;
			}
		}
		*width = w;
		*height = h;
		return buffer;
	}
	return NULL;
}

//===========================================================================
//
//	Deletes all allocated resources
//
//===========================================================================

void FTexturePixels::Clean(bool all)
{
	if (mHwTexture)
	{
		if (!all) mHwTexture->Clean(false);
		else
		{
			delete mHwTexture;
			mHwTexture = NULL;
		}
	}
}

// [Doruk-Aksoy] RGBA pixels recoloured through a truecolor font colour's brightness table.
static void RecolorByLuminance(unsigned char *buffer, int count, const PalEntry *table)
{
	uint32_t argb[256];
	for (int i = 0; i < 256; i++) argb[i] = table[i].d;
	zx::truecolorfont::ComputeLuminanceRecolor(buffer, count, zx::truecolorfont::kRGBA, argb);
}

//===========================================================================
//
//	Initializes the buffer for the texture data
//
//===========================================================================

unsigned char * FTexturePixels::CreateTexBuffer(int translation, int & w, int & h, FTexture *hirescheck, bool createexpanded)
{
	unsigned char * buffer;
	int W, H;

	// [Doruk-Aksoy] Ported from uzdoom@5f02b92cd0843026a6bc20743915333041c96cd7: a luminosity translation makes the pixels untranslated, then recolours them by brightness.
	const PalEntry *luminance = FTranslationPalette::GetLuminanceTable(translation);
	if (luminance != NULL) translation = 0;

	// Textures that are already scaled in the texture lump will not get replaced
	// by hires textures
	if (r_texture_usehires && hirescheck != NULL)
	{
		buffer = LoadHiresTexture (hirescheck, &w, &h);
		if (buffer)
		{
			if (luminance != NULL) RecolorByLuminance(buffer, w * h, luminance);
			return buffer;
		}
	}

	int exx = bExpandFlag && createexpanded;

	W = w = tex->GetWidth() + 2 * exx;
	H = h = tex->GetHeight() + 2 * exx;


	buffer=new unsigned char[W*(H+1)*4];
	memset(buffer, 0, W * (H+1) * 4);

	FTextureBitmap bmp(buffer, W*4, W, H);
	bmp.SetTranslationInfo(translation);

	if (tex->bComplex)
	{
		FBitmap imgCreate;

		// The texture contains special processing so it must be composited using the
		// base bitmap class and then be converted as a whole.
		if (imgCreate.Create(W, H))
		{
			memset(imgCreate.GetPixels(), 0, W * H * 4);
			int trans = tex->CopyTrueColorPixels(&imgCreate, exx, exx);
			bmp.CopyPixelDataRGB(0, 0, imgCreate.GetPixels(), W, H, 4, W * 4, 0, CF_BGRA);
			tex->CheckTrans(buffer, W*H, trans);
			bIsTransparent = tex->gl_info.mIsTransparent;
		}
	}
	else if (zx::materials::ComputeUsesPartialTranslation(gameinfo.fua_partialTranslations, tex->bComplex, tex->UseBasePalette(), translation))
	{
		// [Doruk-Aksoy] The picture's own colours and its base-palette copy tell which texels the translation changes (fua_partialtranslations).
		std::vector<unsigned char> own((size_t)W * (H + 1) * 4, 0);
		FTextureBitmap ownBmp(own.data(), W * 4, W, H);
		int trans = tex->CopyTrueColorPixels(&ownBmp, exx, exx);
		if (const zx::materials::ReferencePalette *ref = zx::materials::GetTranslationReference())
		{
			// [Doruk-Aksoy] fua_translationpalette: texels match the mod's palette, and the translation's table says which of its entries change.
			const uint32_t *translated = (const uint32_t *)FTranslationPalette::GetPalette(translation);
			bool changed[256];
			zx::materials::ComputeChangedEntries(translated, (const uint32_t *)GPalette.BaseColors, changed);
			zx::materials::ComputeReferenceTranslation(own.data(), buffer, W * H, *ref, translated, changed);
		}
		else
		{
			std::vector<unsigned char> flat(own.size(), 0);
			FTextureBitmap flatBmp(flat.data(), W * 4, W, H);
			tex->FTexture::CopyTrueColorPixels(&flatBmp, exx, exx);
			tex->FTexture::CopyTrueColorPixels(&bmp, exx, exx);
			zx::materials::ComputePartialTranslation(own.data(), flat.data(), buffer, W * H);
		}
		tex->CheckTrans(buffer, W*H, trans);
		bIsTransparent = tex->gl_info.mIsTransparent;
	}
	else if (translation<=0)
	{
		int trans = tex->CopyTrueColorPixels(&bmp, exx, exx);
		tex->CheckTrans(buffer, W*H, trans);
		bIsTransparent = tex->gl_info.mIsTransparent;
	}
	else
	{
		// When using translations everything must be mapped to the base palette.
		// Since FTexture's method is doing exactly that by calling GetPixels let's use that here
		// to do all the dirty work for us. ;)
		tex->FTexture::CopyTrueColorPixels(&bmp, exx, exx);
		bIsTransparent = 0;
	}
	if (luminance != NULL) RecolorByLuminance(buffer, W * H, luminance);

	// if we just want the texture for some checks there's no need for upsampling.
	if (!createexpanded) return buffer;

	// [BB] The hqnx upsampling (not the scaleN one) destroys partial transparency, don't upsamle textures using it.
	// [BB] Potentially upsample the buffer.
	return gl_CreateUpsampledTextureBuffer ( tex, buffer, W, H, w, h, !!bIsTransparent);
}

//===========================================================================
//
//
//
//===========================================================================
FTexturePixels * FMaterial::ValidateSysTexture(FTexture * tex, bool expand)
{
	if (tex	&& tex->UseType!=FTexture::TEX_Null)
	{
		FTexturePixels *gltex = tex->gl_info.SystemTexture[expand];
		if (gltex == NULL)
		{
			gltex = new FTexturePixels(tex, expand);
		}
		return gltex;
	}
	return NULL;
}

//===========================================================================
//
// Constructor
//
//===========================================================================
// [rc4l] Never destroyed, since the texture manager's own destruction at exit comes after it and each texture's material still looks itself up here.
TArray<FMaterial *> &FMaterial::mMaterials = *new TArray<FMaterial *>;

FMaterial::FMaterial(FTexture * tx, bool expanded)
{
	mShaderIndex = 0;
	tex = tx;

	switch (zx::materials::ComputeMaterialDraw(tx->bWarped, !!tx->bHasCanvas, tx->gl_info.shaderindex, kFirstUserShader))
	{
	case zx::materials::kDrawWarp:
		mShaderIndex = tx->bWarped;
		tx->gl_info.shaderspeed = static_cast<FWarpTexture*>(tx)->GetSpeed();
		break;
	case zx::materials::kDrawCanvas:
		break;
	case zx::materials::kDrawUserShader:
		mShaderIndex = tx->gl_info.shaderindex;
		break;
	case zx::materials::kDrawPlain:
		tx->CreateDefaultBrightmap();
		if (tx->gl_info.Brightmap != NULL)
		{
			ValidateSysTexture(tx->gl_info.Brightmap, expanded);
			FTextureLayer layer = {tx->gl_info.Brightmap, false};
			mTextureLayers.Push(layer);
			mShaderIndex = 3;
		}
		break;
	}
	mBaseLayer = ValidateSysTexture(tx, expanded);
	FTexture *basetex = PixelSource(tx, expanded);
	if (basetex != tx) mBaseLayer = ValidateSysTexture(basetex, expanded);

	// [rc4l] A sprite's frame and trim are worked out from its unframed picture.
	mTrim[0] = mTrim[1] = mTrim[2] = mTrim[3] = 0;
	mTrimmed = expanded && TrimBorders(mTrim);
	mExpanded = expanded;
	Relayout();

	mTextureLayers.ShrinkToFit();
	mMaterials.Push(this);
	tx->gl_info.Material[expanded] = this;
	if (tx->bHasCanvas) tx->gl_info.mIsTransparent = 0;
}

void FMaterial::Relayout()
{
	using zx::spriteoffsets::ComputeSpriteOffset;
	const zx::materials::MaterialSource src = { tex->GetWidth(), tex->GetHeight(), tex->LeftOffset, tex->TopOffset,
		tex->GetScaledWidth(), tex->GetScaledHeight(), FIXED2FLOAT(tex->xScale), FIXED2FLOAT(tex->yScale),
		ComputeSpriteOffset(tex->LeftOffset, tex->SpriteLeftOffset, tex->bSpriteOffsets, r_spriteadjust),
		ComputeSpriteOffset(tex->TopOffset, tex->SpriteTopOffset, tex->bSpriteOffsets, r_spriteadjust) };
	mLayout = zx::materials::ComputeMaterialLayout(src, mExpanded, mTrimmed, mTrim);
	// [Doruk-Aksoy] A cropped sprite is placed as its framed one is, only its texture coordinates spanning all of its cut texture.
	if (mCropped) mLayout = zx::materials::ComputeCroppedLayout(mLayout);
}

void FMaterial::RelayoutAll()
{
	for (unsigned i = 0; i < mMaterials.Size(); i++)
	{
		mMaterials[i]->Relayout();
	}
	// [Doruk-Aksoy] The flush drops the sprite frames published from the old layouts.
	FlushAll();
}

//===========================================================================
//
// Destructor
//
//===========================================================================

FMaterial::~FMaterial()
{
	// [Doruk-Aksoy] The renderer forgets this address now, or the next material allocated there (a save picture made again on each mouse move) draws this one's texture.
	zx::materials::NoteMaterialGone(this);
	for(unsigned i=0;i<mMaterials.Size();i++)
	{
		if (mMaterials[i]==this)
		{
			mMaterials.Delete(i);
			break;
		}
	}

}

// [Doruk-Aksoy] A texture's materials cleaned so its next draw makes them again (a status bar face given a new remap), unless this precache keeps them; moved from GL (Legacy), whose no-GL stub left the backend drawing the old ones.
void FTexture::UncacheGL()
{
	if (gl_info.precacheTime != TexMan.precacheTime)
	{
		if (gl_info.Material[0]) gl_info.Material[0]->Clean(true);
		if (gl_info.Material[1]) gl_info.Material[1]->Clean(true);
		if (gl_info.Material[2]) gl_info.Material[2]->Clean(true);
		gl_info.precacheTime = 0;
	}
}

//===========================================================================
//
//	Finds gaps in the texture which can be skipped by the renderer
//  This was mainly added to speed up one area in E4M6 of 007LTSD
//
//===========================================================================

bool FMaterial::TrimBorders(int *rect)
{
	// [Doruk-Aksoy] Found ahead on the pool (TrimSpritesAhead) or for another material of this picture, else here.
	if (!mBaseLayer->TrimMeasured())
	{
		ZX_ZONE("load/material_trim");   // [Doruk-Aksoy] a sprite's picture made to find its opaque bounds
		mBaseLayer->MeasureTrim();
	}
	return mBaseLayer->TrimOf(tex->GetWidth(), tex->GetHeight(), rect);
}

void FTexturePixels::MeasureTrim()
{
	int w = 0, h = 0;
	unsigned char *buffer = CreateTexBuffer(0, w, h, NULL, false);
	mTrimFound = buffer != NULL && zx::materials::ComputeTrimBorders(buffer, w, h, mTrimRect);
	mTrimW = buffer != NULL ? w : 0;
	mTrimH = buffer != NULL ? h : 0;
	delete[] buffer;
}

bool FTexturePixels::TrimOf(int width, int height, int rect[4]) const
{
	// [rc4l] External hires replacements cannot be trimmed.
	if (!mTrimFound || mTrimW != width || mTrimH != height) return false;
	for (int i = 0; i < 4; i++) rect[i] = mTrimRect[i];
	return true;
}

// [rc4l] The pixels of an extra layer, an animated one through its animation.
FTexturePixels *FMaterial::GetLayerPixels(int layer) const
{
	const FTextureLayer &l = mTextureLayers[layer - 1];
	FTexture *t = l.texture;
	if (l.animated)
	{
		t = TexMan(l.texture->id);
		ValidateSysTexture(t, mExpanded);
	}
	return t->gl_info.SystemTexture[mExpanded];
}

//===========================================================================
//
// Retrieve texture coordinate info for per-wall scaling
//
//===========================================================================

void FMaterial::GetTexCoordInfo(FTexCoordInfo *tci, fixed_t x, fixed_t y) const
{
	const TexCoordSource src = { mLayout.width, mLayout.height, mLayout.renderWidth, mLayout.renderHeight,
		tex->xScale, tex->yScale, !!tex->bHasCanvas, !!tex->bWorldPanning };
	ComputeTexCoordInfo(src, x, y, tci);
}

//===========================================================================
//
//
//
//===========================================================================

int FMaterial::GetAreas(FloatRect **pAreas) const
{
	if (mShaderIndex == 0)	// texture splitting can only be done if there's no attached effects
	{
		FTexture *tex = mBaseLayer->tex;
		*pAreas = tex->gl_info.areas;
		return tex->gl_info.areacount;
	}
	else
	{
		return 0;
	}
}

// [rc4l] Whether the texture has partly see-through texels, which the first ask decodes.
bool FMaterial::GetTransparent() const
{
	if (mBaseLayer->bIsTransparent == -1)
	{
		if (!mBaseLayer->tex->bHasCanvas)
		{
			int w, h;
			unsigned char *buffer = CreateTexBuffer(0, w, h);
			delete [] buffer;
		}
		else
		{
			mBaseLayer->bIsTransparent = 0;
		}
	}
	return !!mBaseLayer->bIsTransparent;
}

//==========================================================================
//
// Gets a texture from the texture manager and checks its validity for
// GL rendering.
//
//==========================================================================

FMaterial *FMaterial::Existing(FTexture *tex, bool expand)
{
	return tex->gl_info.Material[expand && !tex->gl_info.bNoExpand];
}

FMaterial::FMaterial(const FMaterial *framed, const int crop[4], bool ownCrop)
{
	tex = framed->tex;
	mBaseLayer = framed->mBaseLayer;
	mShaderIndex = framed->mShaderIndex;
	mTextureLayers = framed->mTextureLayers;
	mExpanded = true;
	mTrimmed = framed->mTrimmed;
	mCropped = true;
	mCropOwn = ownCrop;
	for (int i = 0; i < 4; i++)
	{
		mTrim[i] = framed->mTrim[i];
		mCrop[i] = crop[i];
	}
	Relayout();
	mMaterials.Push(this);
	tex->gl_info.Material[2] = this;
}

bool FMaterial::CropsTo(int crop[4])
{
	FTexture *bright = tex->gl_info.Brightmap;
	const zx::materials::SpriteCropLayers layers = zx::materials::ComputeSpriteCropLayers(mShaderIndex, (int)mTextureLayers.Size(), bright != NULL,
		mTextureLayers.Size() == 1 && mTextureLayers[0].texture == bright);
	if (mCropRefused || !mExpanded || mCropped || !mTrimmed || layers == zx::materials::kCropRefused || tex->bHasCanvas || tex->bWarped ||
		(r_texture_usehires && mBaseLayer->FindHires(tex)) || !zx::materials::ComputeSpriteCrop(mTrim, mLayout.width, mLayout.height, crop) ||
		(layers == zx::materials::kCropWithBrightmap && BrightmapCutTo(crop) == NULL))
	{
		mCropRefused = true;
		return false;
	}
	return true;
}

FMaterial *FMaterial::ExistingSprite(FTexture *tex, bool cropAllowed)
{
	if (cropAllowed && tex->gl_info.Material[2] != NULL && tex->gl_info.Material[2]->mCropOwn) return tex->gl_info.Material[2];
	return Existing(tex, true);
}

FMaterial *FMaterial::ValidateSprite(FTexture *tex, bool cropAllowed)
{
	FMaterial *framed = ValidateTexture(tex, true);
	if (!cropAllowed || framed == NULL) return framed;
	// [Doruk-Aksoy] A brightmap's cut to another sprite's crop is not its own sprite crop.
	if (tex->gl_info.Material[2] != NULL) return tex->gl_info.Material[2]->mCropOwn ? tex->gl_info.Material[2] : framed;
	int crop[4];
	if (!framed->CropsTo(crop)) return framed;
	// [Doruk-Aksoy] Its brightmap cut alike first, so the sprite never draws cropped over a framed brightmap.
	FMaterial *bright = tex->gl_info.Brightmap != NULL ? framed->BrightmapCutTo(crop) : NULL;
	if (bright != NULL && tex->gl_info.Brightmap->gl_info.Material[2] == NULL) new FMaterial(bright, crop, false);
	return new FMaterial(framed, crop);
}

FMaterial *FMaterial::BrightmapCutTo(const int crop[4])
{
	FTexture *bright = tex->gl_info.Brightmap;
	FMaterial *framed = ValidateTexture(bright, true);
	if (framed == NULL || !framed->mExpanded || framed->mShaderIndex != 0 || framed->mTextureLayers.Size() != 0 || bright->bHasCanvas || bright->bWarped ||
		framed->mLayout.width != mLayout.width || framed->mLayout.height != mLayout.height || (r_texture_usehires && framed->mBaseLayer->FindHires(bright)))
		return NULL;
	const FMaterial *cut = bright->gl_info.Material[2];
	return cut == NULL || (!cut->mCropOwn && zx::materials::ComputeSameCrop(cut->mCrop, crop)) ? framed : NULL;
}

FMaterial *FMaterial::BrightmapOf(const FMaterial *base)
{
	FTexture *bright = base->tex->gl_info.Brightmap;
	if (bright == NULL) return NULL;
	FMaterial *framed = ValidateTexture(bright, base->mExpanded);
	FMaterial *cut = bright->gl_info.Material[2];
	return base->mCropped && cut != NULL && zx::materials::ComputeSameCrop(cut->mCrop, base->mCrop) ? cut : framed;
}

FMaterial * FMaterial::ValidateTexture(FTexture * tex, bool expand)
{
	if (tex == NULL || tex->UseType == FTexture::TEX_Null) return NULL;
	FMaterial *mat = Existing(tex, expand);
	if (mat != NULL) return mat;
	// [rc4l] A texture the one-texel frame cannot apply to gives it up for good, as the first ask for it finds.
	if (expand && !tex->gl_info.bNoExpand && !ExpandsAsSprite(tex))
	{
		mat = Existing(tex, expand);
		if (mat != NULL) return mat;
	}
	return new FMaterial(tex, expand && !tex->gl_info.bNoExpand);
}

bool FMaterial::ExpandsAsSprite(FTexture *tex)
{
	if (tex->gl_info.bNoExpand) return false;
	FTexture *bright = tex->gl_info.Brightmap;
	const bool sizeDiffers = bright != NULL && (tex->GetWidth() != bright->GetWidth() || tex->GetHeight() != bright->GetHeight());
	const zx::materials::MaterialDraw draw = zx::materials::ComputeMaterialDraw(tex->bWarped, !!tex->bHasCanvas, tex->gl_info.shaderindex, kFirstUserShader);
	if (zx::materials::ComputeMaterialExpands(draw, sizeDiffers)) return true;
	tex->gl_info.bNoExpand = true;
	return false;
}

FTexturePixels *FMaterial::SpriteTrimLayer(FTexture *tex)
{
	if (tex == NULL || tex->UseType == FTexture::TEX_Null || Existing(tex, true) != NULL || !ExpandsAsSprite(tex)) return NULL;
	FTexturePixels *base = ValidateSysTexture(PixelSource(tex, true), true);
	return base != NULL && !base->TrimMeasured() ? base : NULL;
}

unsigned char *FMaterial::TextureBuffer(FTexture *tex, int &w, int &h)
{
	FMaterial *gltex = ValidateTexture(tex, false);
	return gltex != NULL ? gltex->CreateTexBuffer(0, w, h) : NULL;
}

FMaterial * FMaterial::ValidateTexture(FTextureID no, bool expand, bool translate)
{
	return ValidateTexture(translate? TexMan(no) : TexMan[no], expand);
}


//==========================================================================
//
// Flushes all hardware dependent data
//
//==========================================================================

void FMaterial::FlushAll()
{
	zx::materials::NoteTexturesFlushed();   // [rc4l] the backend's copies go too, at its next frame
	for(int i=mMaterials.Size()-1;i>=0;i--)
	{
		mMaterials[i]->Clean(true);
	}
	// This is for shader layers. All shader layers must be managed by the texture manager
	// so this will catch everything.
	for(int i=TexMan.NumTextures()-1;i>=0;i--)
	{
		for (int j = 0; j < 2; j++)
		{
			FTexturePixels *gltex = TexMan.ByIndex(i)->gl_info.SystemTexture[j];
			if (gltex != NULL) gltex->Clean(true);
		}
	}
}
