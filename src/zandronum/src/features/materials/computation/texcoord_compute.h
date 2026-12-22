// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] How a wall's texture offsets and width scale on a material (GL's FTexCoordInfo), which both renderers map walls by: moved here from gl/textures/gl_material.h, which includes it.

#ifndef ZX_TEXCOORD_COMPUTE_H
#define ZX_TEXCOORD_COMPUTE_H

#include "basictypes.h"
#include "computation/fixedmath.h"

// [rc4l] A sidedef offset in texels once the texture's and the sidedef's scale (`scale`) are applied; world panning keeps the offset in map units.
fixed_t ComputeTexCoordOffset(fixed_t offset, fixed_t scale, bool worldPanning);

// [Doruk-Aksoy] A texture's drawn size in one axis at a sidedef's scale, its texel count over the scale rounded up as UZDoom's RoundUp does with the scale as written.
int ComputeScaledRenderSize(int size, fixed_t scale);

// [rc4l] The width texture offsets wrap at: the texture's own, or with world panning the width it is drawn at.
fixed_t ComputeTexAdjustWidth(int renderWidth, int width, fixed_t tempScale, bool worldPanning);

struct FTexCoordInfo
{
	int mRenderWidth;
	int mRenderHeight;
	int mWidth;
	fixed_t mScaleX;
	fixed_t mScaleY;
	fixed_t mTempScaleX;
	fixed_t mTempScaleY;
	bool mWorldPanning;

	float FloatToTexU(float v) const { return v / mRenderWidth; }
	float FloatToTexV(float v) const { return v / mRenderHeight; }
	fixed_t RowOffset(fixed_t ofs) const { return ComputeTexCoordOffset(ofs, mScaleY, mWorldPanning); }
	fixed_t TextureOffset(fixed_t ofs) const { return ComputeTexCoordOffset(ofs, mScaleX, mWorldPanning); }
	fixed_t TextureAdjustWidth() const { return ComputeTexAdjustWidth(mRenderWidth, mWidth, mTempScaleX, mWorldPanning); }
};

// [rc4l] A material's FTexCoordInfo (GL's FMaterial::GetTexCoordInfo): its texel and drawn sizes and its texture's scale, at a sidedef's scale `x` and `y`, a camera texture drawn upside down.
struct TexCoordSource
{
	int width, height;
	int renderWidth, renderHeight;
	fixed_t xScale, yScale;
	bool canvas;
	bool worldPanning;
};
void ComputeTexCoordInfo(const TexCoordSource &src, fixed_t x, fixed_t y, FTexCoordInfo *tci);

#endif // ZX_TEXCOORD_COMPUTE_H
