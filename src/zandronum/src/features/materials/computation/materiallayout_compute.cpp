// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/materials/computation/materiallayout_compute.h"

#include <cstddef>

namespace zx { namespace materials {

namespace {

void PlaceSprite(MaterialLayout &l, float xScale, float yScale, int spriteLeftOffset, int spriteTopOffset)
{
	l.spriteLeft = -spriteLeftOffset / xScale;
	l.spriteTop = -spriteTopOffset / yScale;
	l.spriteWidth = l.width / xScale;
	l.spriteHeight = l.height / yScale;
}

} // namespace

MaterialLayout ComputeMaterialLayout(const MaterialSource &src, bool expanded, bool trimmed, const int trim[4])
{
	MaterialLayout l;
	l.width = src.width;
	l.height = src.height;
	l.leftOffset = src.leftOffset;
	l.topOffset = src.topOffset;
	l.renderWidth = src.renderWidth;
	l.renderHeight = src.renderHeight;
	l.spriteU[0] = l.spriteV[0] = 0.f;
	l.spriteU[1] = l.spriteV[1] = 1.f;
	PlaceSprite(l, src.xScale, src.yScale, src.spriteLeftOffset, src.spriteTopOffset);
	if (!expanded) return l;

	// [rc4l] A one-texel transparent frame round a sprite, so texture filtering does not cut its edges.
	const int oldwidth = l.width, oldheight = l.height;
	l.width += 2;
	l.height += 2;
	l.leftOffset += 1;
	l.topOffset += 1;
	l.renderWidth = l.renderWidth * l.width / oldwidth;
	l.renderHeight = l.renderHeight * l.height / oldheight;
	PlaceSprite(l, src.xScale, src.yScale, src.spriteLeftOffset + 1, src.spriteTopOffset + 1);
	if (!trimmed) return l;

	l.spriteLeft += trim[0] / src.xScale;
	l.spriteTop += trim[1] / src.yScale;
	l.spriteWidth -= (oldwidth - trim[2]) / src.xScale;
	l.spriteHeight -= (oldheight - trim[3]) / src.yScale;
	l.spriteU[0] = trim[0] / (float)l.width;
	l.spriteV[0] = trim[1] / (float)l.height;
	l.spriteU[1] -= (oldwidth - trim[0] - trim[2]) / (float)l.width;
	l.spriteV[1] -= (oldheight - trim[1] - trim[3]) / (float)l.height;
	return l;
}

bool ComputeSpriteCrop(const int trim[4], int framedWidth, int framedHeight, int crop[4])
{
	crop[0] = trim[0];
	crop[1] = trim[1];
	crop[2] = trim[2] + 2;
	crop[3] = trim[3] + 2;
	return crop[2] < framedWidth || crop[3] < framedHeight;
}

MaterialLayout ComputeCroppedLayout(const MaterialLayout &framed)
{
	MaterialLayout l = framed;
	l.spriteU[0] = l.spriteV[0] = 0.f;
	l.spriteU[1] = l.spriteV[1] = 1.f;
	return l;
}

bool ComputeCropInBuffer(const int crop[4], int framedWidth, int framedHeight, int bufWidth, int bufHeight, int out[4])
{
	if (framedWidth <= 0 || framedHeight <= 0 || bufWidth <= 0 || bufHeight <= 0) return false;
	if (bufWidth % framedWidth == 0 && bufHeight % framedHeight == 0)
	{
		const int sx = bufWidth / framedWidth, sy = bufHeight / framedHeight;
		out[0] = crop[0] * sx; out[1] = crop[1] * sy;
		out[2] = crop[2] * sx; out[3] = crop[3] * sy;
	}
	else
	{
		// [Doruk-Aksoy] Another size (a hires picture swapped in later) keeps every texel the crop touches.
		const long long x0 = (long long)crop[0] * bufWidth / framedWidth, y0 = (long long)crop[1] * bufHeight / framedHeight;
		const long long x1 = ((long long)(crop[0] + crop[2]) * bufWidth + framedWidth - 1) / framedWidth;
		const long long y1 = ((long long)(crop[1] + crop[3]) * bufHeight + framedHeight - 1) / framedHeight;
		out[0] = (int)x0; out[1] = (int)y0; out[2] = (int)(x1 - x0); out[3] = (int)(y1 - y0);
	}
	if (out[0] < 0 || out[1] < 0 || out[0] + out[2] > bufWidth || out[1] + out[3] > bufHeight) return false;
	return out[2] > 0 && out[3] > 0;
}

void ComputeCropPixels(const unsigned char *src, int srcWidth, const int rect[4], unsigned char *dst)
{
	for (int y = 0; y < rect[3]; y++)
	{
		const unsigned char *row = src + ((size_t)(rect[1] + y) * srcWidth + rect[0]) * 4;
		unsigned char *out = dst + (size_t)y * rect[2] * 4;
		for (int b = 0; b < rect[2] * 4; b++) out[b] = row[b];
	}
}

bool ComputeTrimBorders(const unsigned char *rgba, int w, int h, int rect[4])
{
	const int size = w * h;
	if (size == 1) return false;

	int first;
	for (first = 0; first < size; first++)
	{
		if (rgba[first * 4 + 3] != 0) break;
	}
	if (first >= size)
	{
		rect[0] = 0;
		rect[1] = 0;
		rect[2] = 1;
		rect[3] = 1;
		return true;
	}

	int last;
	for (last = size - 1; last > first; last--)
	{
		if (rgba[last * 4 + 3] != 0) break;
	}

	rect[1] = first / w;
	rect[3] = 1 + last / w - rect[1];
	const unsigned char *rows = rgba + rect[1] * w * 4;
	const int rowCount = rect[3];

	// [rc4l] A column is see-through when no row in the opaque band has alpha in it.
	auto columnOpaque = [&](int x) {
		for (int y = 0; y < rowCount; y++)
		{
			if (rows[(x + y * w) * 4 + 3] != 0) return true;
		}
		return false;
	};

	rect[0] = 0;
	while (!columnOpaque(rect[0])) rect[0]++;
	rect[2] = w - rect[0];
	for (int x = w - 1; rect[2] > 1 && !columnOpaque(x); x--) rect[2]--;
	return true;
}

int ComputeStoredDimension(int value, int maxSize)
{
	return (maxSize > 0 && value > maxSize) ? maxSize : value;
}

MaterialDraw ComputeMaterialDraw(int warp, bool canvas, int shaderIndex, int firstUserShader)
{
	if (warp) return kDrawWarp;
	if (canvas) return kDrawCanvas;
	if (shaderIndex >= firstUserShader) return kDrawUserShader;
	return kDrawPlain;
}

bool ComputeMaterialExpands(MaterialDraw draw, bool brightmapSizeDiffers)
{
	return draw == kDrawPlain && !brightmapSizeDiffers;
}

SpriteCropLayers ComputeSpriteCropLayers(int shaderIndex, int layerCount, bool hasBrightmap, bool layerIsBrightmap)
{
	if (shaderIndex == 0 && layerCount == 0 && !hasBrightmap) return kCropPlain;
	// [Doruk-Aksoy] Shader 3 is the brightmap pass FMaterial gives a plain texture with a brightmap.
	if (shaderIndex == 3 && layerCount == 1 && hasBrightmap && layerIsBrightmap) return kCropWithBrightmap;
	return kCropRefused;
}

bool ComputeSameCrop(const int a[4], const int b[4])
{
	return a[0] == b[0] && a[1] == b[1] && a[2] == b[2] && a[3] == b[3];
}

}} // namespace zx::materials
