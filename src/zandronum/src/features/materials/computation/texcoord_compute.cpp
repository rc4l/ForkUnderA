// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/materials/computation/texcoord_compute.h"

#include <cmath>

fixed_t ComputeTexCoordOffset(fixed_t offset, fixed_t scale, bool worldPanning)
{
	// [Doruk-Aksoy] Divided by the scale's size alone, so a flipped texture moves the way an unflipped one does (UZDoom 32da1de, f373752b4f).
	const fixed_t size = scale < 0 ? -scale : scale;
	if (size == FRACUNIT || worldPanning) return offset;
	return FixedDiv(offset, size);
}

int ComputeScaledRenderSize(int size, fixed_t scale)
{
	const double raw = (double)scale.Raw();
	if (raw == 0)
		return size;
	const double drawn = size * 65536.0 / raw;
	// [Doruk-Aksoy] A stored scale is within half a raw unit of the one written, so a size that lands that close past a whole number is that number.
	const double slack = std::fabs(drawn) * 0.5 / (std::fabs(raw) - 0.5) + 1e-6;
	return (int)std::ceil(drawn - slack);
}

// [rc4l] One axis: the drawn size and scale as they are, or at the sidedef's scale its texel count over the scale, rounded up.
static void ScaleAxis(int size, int renderSize, fixed_t texScale, fixed_t sideScale, int &outRender, fixed_t &outScale, fixed_t &outTemp)
{
	if (sideScale == FRACUNIT)
	{
		outRender = renderSize;
		outScale = texScale;
		outTemp = FRACUNIT;
		return;
	}
	const fixed_t scale = FixedMul(sideScale, texScale);
	outRender = ComputeScaledRenderSize(size, scale);
	outScale = scale;
	outTemp = sideScale;
}

void ComputeTexCoordInfo(const TexCoordSource &src, fixed_t x, fixed_t y, FTexCoordInfo *tci)
{
	ScaleAxis(src.width, src.renderWidth, src.xScale, x, tci->mRenderWidth, tci->mScaleX, tci->mTempScaleX);
	ScaleAxis(src.height, src.renderHeight, src.yScale, y, tci->mRenderHeight, tci->mScaleY, tci->mTempScaleY);
	if (src.canvas)
	{
		tci->mScaleY = -tci->mScaleY;
		tci->mRenderHeight = -tci->mRenderHeight;
	}
	tci->mWorldPanning = src.worldPanning;
	tci->mWidth = src.width;
}

fixed_t ComputeTexAdjustWidth(int renderWidth, int width, fixed_t tempScale, bool worldPanning)
{
	if (!worldPanning) return fixed_t::FromRaw(width);
	const fixed_t size = tempScale < 0 ? -tempScale : tempScale;
	if (size == FRACUNIT) return fixed_t::FromRaw(renderWidth);
	return FixedDiv(fixed_t::FromRaw(width), size);
}
