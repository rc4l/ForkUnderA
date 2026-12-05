// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] DrawPSprite and DrawPlayerSprites' arithmetic: where a weapon layer lands on the screen, and the light the weapon is drawn in.

#ifndef ZX_PSPRITEQUAD_COMPUTE_H
#define ZX_PSPRITEQUAD_COMPUTE_H

namespace zx { namespace sprites {

// [rc4l] What DrawPSprite places a layer from: its offset, the frame's sprite rectangle, the layer's scale, the view window and the screen's shape.
struct PSpriteQuadIn
{
	float sx, sy;                                    // [rc4l] the layer's offset with the bob, in 320x200 units
	float rectLeft, rectTop, rectWidth, rectHeight;  // [rc4l] the material's sprite rectangle
	float scaleX, scaleY;                            // [rc4l] A_OverlayScale's, which [Doruk-Aksoy] ComputePSpriteCorners applies about the pivot as UZDoom
	float viewWidth, viewHeight;                     // [rc4l] viewwidth and viewheight
	float windowX, windowY;                          // [rc4l] viewwindowx and viewwindowy
	float widescreenRatio;
	bool  tallerThanWide;                            // [rc4l] AspectTallerThanWide
	float yAdjust;                                   // [rc4l] how far the weapon's YAdjust lowers it, 0 for none
	float screenWidth, screenHeight;                 // [rc4l] SCREENWIDTH and SCREENHEIGHT
	bool  mirror;                                    // [rc4l] PSPF_MIRROR, reflecting the layer about the view's middle
	float baseScaleX = 1.0f, baseScaleY = 1.2f;      // [Doruk-Aksoy] the weapon's WeaponScaleX and WeaponScaleY, Doom's 1.2 aspect by default (uzdoom@0b93aef776)
};

struct PSpriteQuad
{
	float x1, y1, x2, y2;                            // [rc4l] screen pixels, the window offset included
	float unitX, unitY;                              // [Doruk-Aksoy] screen pixels to one 320x200 unit across and down
};

// [rc4l] The layer's screen rectangle before its scale, rotation and corner shifts.
// [Doruk-Aksoy] uzdoom@8f74cebd44: drawn wherever it lies, since its corners can be moved back in; false only for a WeaponScaleY of 0.
bool ComputePSpriteQuad(const PSpriteQuadIn &in, PSpriteQuad &out);

// [Doruk-Aksoy] uzdoom@8f74cebd44, 7c4c0163a3 and c41733e436: what turns, scales and bends a layer beyond its rectangle.
struct PSpriteTransform
{
	float coordX[4] = { 0, 0, 0, 0 }, coordY[4] = { 0, 0, 0, 0 };   // [Doruk-Aksoy] A_OverlayVertexOffset's, top left, bottom left, top right, bottom right
	double rotation = 0;                             // [Doruk-Aksoy] A_OverlayRotate's degrees
	float pivotX = 0, pivotY = 0;                    // [Doruk-Aksoy] A_OverlayPivot's
	int hAlign = 0, vAlign = 0;                      // [Doruk-Aksoy] A_OverlayPivotAlign's PSPA_ corner
	bool pivotPercent = false;                       // [Doruk-Aksoy] PSPF_PIVOTPERCENT, the pivot a share of the rectangle
	bool flip = false;                               // [Doruk-Aksoy] PSPF_FLIP, which turns the shifts, pivot and rotation round too
};

// [Doruk-Aksoy] A layer's four corners in screen pixels: top left, bottom left, top right, bottom right.
struct PSpriteCorners
{
	float x[4], y[4];
};

// [Doruk-Aksoy] UZDoom's GetWeaponRect: the rectangle's corners shifted, then scaled (in.scaleX, in.scaleY) and turned about the pivot; false for a scale of 0 on either axis.
bool ComputePSpriteCorners(const PSpriteQuadIn &in, const PSpriteQuad &rect, const PSpriteTransform &t, PSpriteCorners &out);

// [Doruk-Aksoy] What a layer last drew, so the next tic can interpolate its corners from it as UZDoom's Prev and Vert.
struct PSpriteCornerHistory
{
	bool valid = false;
	int tic = 0;
	PSpriteCorners vert, prev;
};

// [Doruk-Aksoy] uzdoom@a6bbddf167: the corners to draw this frame, eased from the last tic's when the layer interpolates, `history` taking this frame's; a tic skipped starts it over.
void ComputePSpriteCornerStep(PSpriteCornerHistory &history, int tic, const PSpriteCorners &cur, bool interpolate, float ticFrac, PSpriteCorners &out);

// [Doruk-Aksoy] Whether corners still make the upright rectangle a plain quad draws.
bool ComputePSpriteCornersUpright(const PSpriteCorners &c);

// [rc4l] Light mode 8's weapon light: the light the software renderer's curve gives a level gl_CalcLightLevel has already raised.
int ComputeSoftWeaponLight(int calcLevel);

// [rc4l] A fullbright layer showing brightens the whole weapon a third of the way to full, except in light mode 8.
int ComputeBrightenedWeaponLight(int lightLevel, bool anyBright, int lightMode);

}} // namespace zx::sprites

#endif // ZX_PSPRITEQUAD_COMPUTE_H
