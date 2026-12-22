// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Where a material's picture sits and how big it is drawn, as GL's FMaterial constructor and TrimBorders worked it out, for any renderer.

#ifndef ZX_MATERIALLAYOUT_COMPUTE_H
#define ZX_MATERIALLAYOUT_COMPUTE_H

namespace zx { namespace materials {

// [rc4l] A material's size and offsets in texels (a sprite's transparent frame included), the size walls and flats draw it at, and a sprite's rectangle about its origin with the texture coordinates of its trimmed edges.
struct MaterialLayout
{
	int width, height;
	int leftOffset, topOffset;
	int renderWidth, renderHeight;
	float spriteU[2], spriteV[2];
	float spriteLeft, spriteTop, spriteWidth, spriteHeight;
};

// [rc4l] A texture's own size, offsets and drawn size, and its scale in texels per unit.
struct MaterialSource
{
	int width, height;
	int leftOffset, topOffset;
	int renderWidth, renderHeight;
	float xScale, yScale;
	// [Doruk-Aksoy] The offsets a world or weapon sprite is placed by, SPROFS's where it set them (features/sprite-offsets).
	int spriteLeftOffset, spriteTopOffset;
};

// [rc4l] The layout of `src`, framed by one transparent texel when `expanded`, its sprite cut to `trim` (left, top, width, height in unframed texels) when `trimmed`.
MaterialLayout ComputeMaterialLayout(const MaterialSource &src, bool expanded, bool trimmed, const int trim[4]);

// [Doruk-Aksoy] The part of a framed sprite its trimmed quad shows (left, top, width, height in framed texels): the trim with its one transparent texel each side; false when that is the whole picture.
bool ComputeSpriteCrop(const int trim[4], int framedWidth, int framedHeight, int crop[4]);

// [Doruk-Aksoy] A framed sprite's layout once its texture holds only its crop: the quad's texture coordinates span the whole texture.
MaterialLayout ComputeCroppedLayout(const MaterialLayout &framed);

// [Doruk-Aksoy] crop, of a framed picture framedWidth x framedHeight, in a copy of it bufWidth x bufHeight (an upscale): exact for a whole-number scale, else widened to whole texels; false when it leaves nothing.
bool ComputeCropInBuffer(const int crop[4], int framedWidth, int framedHeight, int bufWidth, int bufHeight, int out[4]);

// [Doruk-Aksoy] The RGBA texels of rect (left, top, width, height) of a picture srcWidth wide, row by row into dst.
void ComputeCropPixels(const unsigned char *src, int srcWidth, const int rect[4], unsigned char *dst);

// [rc4l] The bounds of an RGBA picture's opaque texels (left, top, width, height): a fully transparent one trims to its corner texel, and a single texel is not trimmed at all.
bool ComputeTrimBorders(const unsigned char *rgba, int w, int h, int rect[4]);

// [rc4l] The size a texture side is stored at on a device whose largest is `maxSize` (none when 0 or less).
int ComputeStoredDimension(int value, int maxSize);

// [rc4l] How a material draws, in FMaterial's order: a warp, a camera texture, a GLDEFS hardware shader, or plain, which a brightmap may light.
enum MaterialDraw { kDrawWarp, kDrawCanvas, kDrawUserShader, kDrawPlain };
MaterialDraw ComputeMaterialDraw(int warp, bool canvas, int shaderIndex, int firstUserShader);

// [rc4l] Whether a sprite's material may take the one-texel frame: only a plain one, and not when its brightmap is another size.
bool ComputeMaterialExpands(MaterialDraw draw, bool brightmapSizeDiffers);

// [Doruk-Aksoy] What a framed sprite's layers allow its crop: none with no layer at all, with its brightmap cut to the same crop when that is its one layer, else no crop.
enum SpriteCropLayers { kCropRefused = 0, kCropPlain, kCropWithBrightmap };
SpriteCropLayers ComputeSpriteCropLayers(int shaderIndex, int layerCount, bool hasBrightmap, bool layerIsBrightmap);
// [Doruk-Aksoy] True when two crops are the same rectangle.
bool ComputeSameCrop(const int a[4], const int b[4]);

}} // namespace zx::materials

#endif // ZX_MATERIALLAYOUT_COMPUTE_H
