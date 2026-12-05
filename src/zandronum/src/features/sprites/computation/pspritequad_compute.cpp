// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/sprites/computation/pspritequad_compute.h"

#include <cmath>

namespace zx { namespace sprites {

bool ComputePSpriteQuad(const PSpriteQuadIn &in, PSpriteQuad &out)
{
	const float vw = in.viewWidth, vh = in.viewHeight;
	// [rc4l] 4:3 over the screen's ratio, so a widescreen view does not stretch the weapon; a tall screen keeps it whole.
	const float scalex = in.baseScaleX * (!in.tallerThanWide ? (4.0f / 3.0f) / in.widescreenRatio : 1.0f) * vw / 320;
	// [Doruk-Aksoy] uzdoom@a111c59286: PSPF_MIRROR places the frame from the view's other side.
	float tx = in.mirror ? ((160 - in.rectWidth) - (in.sx + in.rectLeft)) : (in.sx - (160 - in.rectLeft));
	const float x1 = tx * scalex + vw / 2 + in.windowX;
	tx += in.rectWidth;
	const float x2 = tx * scalex + vw / 2 + in.windowX;

	// [Doruk-Aksoy] A WeaponScaleY of 0 draws nothing, where UZDoom's division by it leaves the quad undefined.
	if (in.baseScaleY == 0) return false;
	// [Doruk-Aksoy] uzdoom@0b93aef776's 120 / WeaponScaleY - 100, as a ratio so the default 1.2 leaves exactly 0, scaling about the view's bottom.
	const float ftextureadj = 100.0f * (1.2f / in.baseScaleY - 1.0f);
	// [rc4l] killough 12/98's texture middle, lowered by the weapon's YAdjust.
	const float ftexturemid = 100.f - in.sy - in.rectTop - in.yAdjust - ftextureadj;
	// [Doruk-Aksoy] Doom's 1.2 aspect is the default WeaponScaleY, so a weapon of its own scales by its share of it.
	const float scale = (in.screenHeight * vw) / (in.screenWidth * 200.0f) * (in.baseScaleY / 1.2f);
	out.y1 = in.windowY + vh / 2 - (ftexturemid * scale);
	out.y2 = out.y1 + (in.rectHeight * scale) + 1;
	out.x1 = x1;
	out.x2 = x2;
	out.unitX = scalex;
	out.unitY = scale;
	return true;
}

// [Doruk-Aksoy] A PSPA_ corner as the share of the rectangle it sits at.
static float AlignShare(int align)
{
	return align == 1 ? 0.5f : align == 2 ? 1.0f : 0.0f;
}

bool ComputePSpriteCorners(const PSpriteQuadIn &in, const PSpriteQuad &rect, const PSpriteTransform &t, PSpriteCorners &out)
{
	const float x1 = rect.x1, y1 = rect.y1, x2 = rect.x2, y2 = rect.y2;
	const float cx[4] = { x1, x1, x2, x2 }, cy[4] = { y1, y2, y1, y2 };
	for (int i = 0; i < 4; i++)
	{
		out.x[i] = cx[i] + (t.flip ? -t.coordX[i] : t.coordX[i]) * rect.unitX;
		out.y[i] = cy[i] + t.coordY[i] * rect.unitY;
	}
	if (t.rotation != 0 || in.scaleX != 0 || in.scaleY != 0)
	{
		const float anchory = AlignShare(t.vAlign);
		const float anchorx = t.flip ? 1.0f - AlignShare(t.hAlign) : AlignShare(t.hAlign);
		const double radians = (t.flip ? -t.rotation : t.rotation) * (3.14159265358979323846 / 180.0);
		const float cosang = (float)cos(radians), sinang = (float)sin(radians);
		const float width = x2 - x1, height = y2 - y1;
		const float px = t.flip ? -t.pivotX : t.pivotX, py = t.pivotY;
		const float xcenter = x1 + width * anchorx + (t.pivotPercent ? width : rect.unitX) * px;
		const float ycenter = y1 + height * anchory + (t.pivotPercent ? height : rect.unitY) * py;
		for (int i = 0; i < 4; i++)
		{
			const float dx = out.x[i] - xcenter, dy = out.y[i] - ycenter;
			out.x[i] = xcenter + in.scaleX * (dx * cosang + dy * sinang);
			out.y[i] = ycenter - in.scaleY * (dx * sinang - dy * cosang);
		}
	}
	return in.scaleX != 0 && in.scaleY != 0;
}

void ComputePSpriteCornerStep(PSpriteCornerHistory &history, int tic, const PSpriteCorners &cur, bool interpolate, float ticFrac, PSpriteCorners &out)
{
	if (!history.valid)
	{
		history.valid = true;
		history.tic = tic;
		history.prev = cur;
	}
	else if (history.tic != tic)
	{
		// [Doruk-Aksoy] A layer missing for a tic or more, or a new level's count, starts over as UZDoom's new layer does.
		history.prev = tic == history.tic + 1 ? history.vert : cur;
		history.tic = tic;
	}
	history.vert = cur;
	out = cur;
	if (!interpolate)
		return;
	for (int i = 0; i < 4; i++)
	{
		out.x[i] = history.prev.x[i] + (cur.x[i] - history.prev.x[i]) * ticFrac;
		out.y[i] = history.prev.y[i] + (cur.y[i] - history.prev.y[i]) * ticFrac;
	}
}

bool ComputePSpriteCornersUpright(const PSpriteCorners &c)
{
	return c.x[0] == c.x[1] && c.x[2] == c.x[3] && c.y[0] == c.y[2] && c.y[1] == c.y[3];
}

int ComputeSoftWeaponLight(int calcLevel)
{
	// [rc4l] Korshun: the brightest the sector could be in software on its 0..63 scale, held in a float as GL holds it.
	float minL = (float)(36.0 / 31.0 - ((calcLevel / 255.0) * (63.0 / 31.0)));
	if (minL < 0) minL = 0;
	else if (minL > 1.0) minL = 1.0;
	return (int)((1.0 - minL) * 255);
}

int ComputeBrightenedWeaponLight(int lightLevel, bool anyBright, int lightMode)
{
	return (anyBright && lightMode != 8) ? (2 * lightLevel + 255) / 3 : lightLevel;
}

}} // namespace zx::sprites
