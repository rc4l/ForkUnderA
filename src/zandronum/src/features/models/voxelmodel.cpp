/*
** voxelmodel.cpp (from gl/models/gl_voxels.cpp)
**
** Voxel management
**
**---------------------------------------------------------------------------
** Copyright 2010 Christoph Oelckers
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

#include "features/models/models.h"
#include "features/rendersettings/rendersettings.h"   // [rc4l] glset.pixelstretch
#include "w_wad.h"
#include "cmdlib.h"
#include "sc_man.h"
#include "m_crc32.h"
#include "c_console.h"
#include "g_game.h"
#include "doomstat.h"
#include "g_level.h"
#include "colormatcher.h"
#include "textures/bitmap.h"
#include "features/models/computation/modelskin_compute.h"   // [Doruk-Aksoy] the skin a surface draws with
#include "features/models/computation/voxelface_compute.h"   // [Doruk-Aksoy] a slab's faces as UZDoom winds them



//===========================================================================
//
// Creates a 16x16 texture from the palette so that we can
// use the existing palette manipulation code to render the voxel
// Otherwise all shaders had to be duplicated and the non-shader code
// would be a lot less efficient.
//
//===========================================================================

class FVoxelTexture : public FTexture
{
public:

	FVoxelTexture(FVoxel *voxel);
	~FVoxelTexture();
	const BYTE *GetColumn (unsigned int column, const Span **spans_out);
	const BYTE *GetPixels ();
	void Unload ();

	int CopyTrueColorPixels(FBitmap *bmp, int x, int y, int rotate, FCopyInfo *inf);
	bool UseBasePalette() { return false; }

protected:
	FVoxel *SourceVox;
	BYTE *Pixels;

};

//===========================================================================
//
//
//
//===========================================================================

FVoxelTexture::FVoxelTexture(FVoxel *vox)
{
	SourceVox = vox;
	Width = 16;
	Height = 16;
	WidthBits = 4;
	HeightBits = 4;
	WidthMask = 15;
	Pixels = NULL;
	gl_info.bNoFilter = true;
	gl_info.bNoCompress = true;
}

//===========================================================================
//
//
//
//===========================================================================

FVoxelTexture::~FVoxelTexture()
{
}

const BYTE *FVoxelTexture::GetColumn (unsigned int column, const Span **spans_out)
{
	// not needed
	return NULL;
}

const BYTE *FVoxelTexture::GetPixels ()
{
	// GetPixels gets called when a translated palette is used so we still need to implement it here.
	if (Pixels == NULL)
	{
		Pixels = new BYTE[256];

		BYTE *pp = SourceVox->Palette;

		// [MGOOOOOO] PROVENANCE: NO UPSTREAM COMMIT -- ours: the translated copy reads these by columns where the untranslated one reads rows, so filling them in entry order drew each colour from the entry with its two hex digits swapped.
		//   SUPERSEDED BY: uzdoom@357163c60d381ee444e452d87dc3d973e2277e76 (2021-03-04) "- Backend update from Raze.", whose FVoxelTexture::CreatePalettedPixels flips the filled block with ImageHelpers::FlipSquareBlock to the same effect.
		//   ON PORT: take that commit's flip and delete ComputeVoxelPaletteColumnMajorIndex here, or the two undo each other.
		if(pp != NULL)
		{
			for(int i=0;i<256;i++, pp+=3)
			{
				PalEntry pe;
				pe.r = (pp[0] << 2) | (pp[0] >> 4);
				pe.g = (pp[1] << 2) | (pp[1] >> 4);
				pe.b = (pp[2] << 2) | (pp[2] >> 4);
				Pixels[zx::models::ComputeVoxelPaletteColumnMajorIndex(i)] = ColorMatcher.Pick(pe);
			}
		}
		else
		{
			for(int i=0;i<256;i++, pp+=3)
			{
				Pixels[zx::models::ComputeVoxelPaletteColumnMajorIndex(i)] = (BYTE)i;
			}
		}
	}
	return Pixels;
}

void FVoxelTexture::Unload ()
{
	if (Pixels != NULL)
	{
		delete[] Pixels;
		Pixels = NULL;
	}
}

//===========================================================================
//
// FVoxelTexture::CopyTrueColorPixels
//
// This creates a dummy 16x16 paletted bitmap and converts that using the
// voxel palette
//
//===========================================================================

int FVoxelTexture::CopyTrueColorPixels(FBitmap *bmp, int x, int y, int rotate, FCopyInfo *inf)
{
	PalEntry pe[256];
	BYTE bitmap[256];
	BYTE *pp = SourceVox->Palette;

	if(pp != NULL)
	{
		for(int i=0;i<256;i++, pp+=3)
		{
			bitmap[i] = (BYTE)i;
			pe[i].r = (pp[0] << 2) | (pp[0] >> 4);
			pe[i].g = (pp[1] << 2) | (pp[1] >> 4);
			pe[i].b = (pp[2] << 2) | (pp[2] >> 4);
			pe[i].a = 255;
		}
	}
	else
	{
		for(int i=0;i<256;i++, pp+=3)
		{
			bitmap[i] = (BYTE)i;
			pe[i] = GPalette.BaseColors[i];
			pe[i].a = 255;
		}
	}
	bmp->CopyPixelData(x, y, bitmap, Width, Height, 1, 16, rotate, pe, inf);
	return 0;
}

//===========================================================================
//
//
//
//===========================================================================

FVoxelModel::FVoxelModel(FVoxel *voxel, bool owned)
{
	mVoxel = voxel;
	mOwningVoxel = owned;
	mPalette = new FVoxelTexture(voxel);
}

//===========================================================================
//
//
//
//===========================================================================

FVoxelModel::~FVoxelModel()
{
	delete mPalette;
	if (mOwningVoxel) delete mVoxel;
}


//===========================================================================
//
//
//
//===========================================================================

unsigned int FVoxelModel::AddVertex(FModelVertex &vert, FVoxelMap &check)
{
	unsigned int index = check[vert];
	if (index == 0xffffffff)
	{
		index = check[vert] =mVertices.Push(vert);
	}
	return index;
}

//===========================================================================
//
//
//
//===========================================================================

void FVoxelModel::AddFace(const int corners[4][3], BYTE col, FVoxelMap &check)
{
	// [rc4l] fixed64: PivotX/Y/Z are 24.8 fixed -- go through double, not raw division
	// on the strong type (idiom carried over from the pre-rewrite file).
	float PivotX = (float)(double(mVoxel->Mips[0].PivotX) / 256.f);
	float PivotY = (float)(double(mVoxel->Mips[0].PivotY) / 256.f);
	float PivotZ = (float)(double(mVoxel->Mips[0].PivotZ) / 256.f);
	FModelVertex vert;
	unsigned int indx[4];

	vert.packedNormal = 0;   // [Doruk-Aksoy] A voxel has no normal, as UZDoom's AddFace says, rather than whatever the stack held.
	zx::models::ComputeVoxelPaletteUV(col, vert.u, vert.v);
	for (int i = 0; i < 4; i++)
	{
		vert.x =  corners[i][0] - PivotX;
		vert.z = -corners[i][1] + PivotY;
		vert.y = -corners[i][2] + PivotZ;
		indx[i] = AddVertex(vert, check);
	}
	int triangles[6];
	zx::models::ComputeVoxelFaceTriangles(triangles);
	for (int i = 0; i < 6; i++) mIndices.Push(indx[triangles[i]]);
}

//===========================================================================
//
//
//
//===========================================================================

void FVoxelModel::MakeSlabPolys(int x, int y, kvxslab_t *voxptr, FVoxelMap &check)
{
	const BYTE *col = voxptr->col;
	int zleng = voxptr->zleng;
	int ztop = voxptr->ztop;
	int cull = voxptr->backfacecull;
	int corners[4][3];

	if (cull & (1 << zx::models::kVoxelTop))
	{
		zx::models::ComputeVoxelSlabFace(zx::models::kVoxelTop, x, y, ztop, ztop, corners);
		AddFace(corners, *col, check);
	}
	int z = ztop;
	while (z < ztop+zleng)
	{
		int c = 0;
		while (z+c < ztop+zleng && col[c] == col[0]) c++;

		for (int side = zx::models::kVoxelWest; side <= zx::models::kVoxelSouth; side++)
		{
			if (!(cull & (1 << side))) continue;
			zx::models::ComputeVoxelSlabFace(side, x, y, z, z+c, corners);
			AddFace(corners, *col, check);
		}
		z+=c;
		col+=c;
	}
	if (cull & (1 << zx::models::kVoxelBottom))
	{
		zx::models::ComputeVoxelSlabFace(zx::models::kVoxelBottom, x, y, ztop+zleng, ztop+zleng, corners);
		AddFace(corners, voxptr->col[zleng-1], check);
	}
}

//===========================================================================
//
//
//
//===========================================================================

void FVoxelModel::Initialize()
{
	FVoxelMap check;
	FVoxelMipLevel *mip = &mVoxel->Mips[0];
	for (int x = 0; x < mip->SizeX; x++)
	{
		BYTE *slabxoffs = &mip->SlabData[mip->OffsetX[x]];
		short *xyoffs = &mip->OffsetXY[x * (mip->SizeY + 1)];
		for (int y = 0; y < mip->SizeY; y++)
		{
			kvxslab_t *voxptr = (kvxslab_t *)(slabxoffs + xyoffs[y]);
			kvxslab_t *voxend = (kvxslab_t *)(slabxoffs + xyoffs[y+1]);
			for (; voxptr < voxend; voxptr = (kvxslab_t *)((BYTE *)voxptr + voxptr->zleng + 3))
			{
				MakeSlabPolys(x, y, voxptr, check);
			}
		}
	}
}

//===========================================================================
//
//
//
//===========================================================================

void FVoxelModel::BuildGeometry()
{
	if (!mGeometry.built)
	{
		Initialize();

		mGeometry.verts = mVertices;
		mGeometry.indices = mIndices;
		mGeometry.indexed = true;
		mGeometry.built = true;
		mNumIndices = mIndices.Size();

		// delete our temporary buffers
		mVertices.Clear();
		mIndices.Clear();
		mVertices.ShrinkToFit();
		mIndices.ShrinkToFit();
	}
}


//===========================================================================
//
//
//
//===========================================================================

bool FVoxelModel::Load(const char * fn, int lumpnum, const char * buffer, int length)
{
	return false;	// not needed
}

//===========================================================================
//
// Voxels don't have frames so always return 0
//
//===========================================================================

int FVoxelModel::FindFrame(const char * name)
{
	return 0;
}

//===========================================================================
//
// Voxels need aspect ratio correction according to the current map's setting
//
//===========================================================================

float FVoxelModel::getAspectFactor()
{
	return glset.pixelstretch;
}

//===========================================================================
//
// Voxels never interpolate between frames, they only have one.
//
//===========================================================================

void FVoxelModel::FrameSurfaces(const FSpriteModelFrame *, int, FTexture * skin, int frame, int frame2, std::vector<FModelSurface> &out)
{
	// [rc4l] A voxel model is one frame, so there is nothing to interpolate -- but it is the same
	// geometry through the same buffers, which is why voxels come back with models rather than
	// needing a path of their own.
	// [Doruk-Aksoy] A MODELDEF voxel with no Skin draws with its own palette, as a VOXELDEF one does, where the null skin crashed GL's draw.
	FModelSurface drawn;
	drawn.skin = zx::models::ComputeModelSurfaceSkin(skin, NULL, mPalette);
	drawn.base1 = drawn.base2 = 0;
	drawn.firstIndex = 0;
	drawn.count = mNumIndices;
	out.push_back(drawn);
}


