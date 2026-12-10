// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Ported from uzdoom@da81b347eaa009b5a88a1aaf1d4b9406ffacc05f: src/common/statusbar/base_sbar.h, the status bar core every status bar derives from.
#ifndef ZX_STATUSBARCORE_H
#define ZX_STATUSBARCORE_H

#include "dobject.h"
#include "doomtype.h"
#include "vectors.h"
#include "zstring.h"
#include "textures/textures.h"
#include "r_data/renderstyle.h"

class FFont;
class FTexture;

// [rc4l] A font with the spacing, monospacing and shadow a script status bar draws it with.
class DHUDFont : public DObject
{
	DECLARE_CLASS(DHUDFont, DObject)
public:
	FFont *mFont = nullptr;
	int mSpacing = 0;
	int mMonospacing = 0;
	int mShadowX = 0;
	int mShadowY = 0;

	DHUDFont() = default;
	DHUDFont(FFont *font, int spacing, int monospacing, int shadowX, int shadowY)
		: mFont(font), mSpacing(spacing), mMonospacing(monospacing), mShadowX(shadowX), mShadowY(shadowY) {}
};

// [rc4l] UZDoom's StatusBarCore: the bar's size and scale, and draws placed by its DI_ flags (computation/statusbarcore_compute).
class DStatusBarCore : public DObject
{
	DECLARE_CLASS(DStatusBarCore, DObject)
public:
	// [rc4l] UZDoom's ST_X and ST_Y, the bar's corner in pixels; FUA's C++ bars keep their own ST_X and ST_Y.
	int BarX = 0;
	int BarY = 0;
	int SBarTop = 0;
	int RelTop = 0;
	int HorizontalResolution = 320;
	int VirticalResolution = 200;
	double Alpha = 1.;
	TVector2<double> SBarScale = { 1., 1. };
	TVector2<double> drawOffset = { 0., 0. };
	TVector2<double> defaultScale = { 1., 1. };
	double drawClip[4] = { 0, 0, 0, 0 };
	bool fullscreenOffsets = false;
	bool ForcedScale = false;
	bool CompleteBorder = false;
	int BaseRelTop = 0;
	int BaseSBarHorizontalResolution = 320;
	int BaseSBarVerticalResolution = 200;
	int BaseHUDHorizontalResolution = 320;
	int BaseHUDVerticalResolution = 200;

	void SetSize(int reltop = 32, int hres = 320, int vres = 200, int hhres = -1, int hvres = -1);
	void SetDrawSize(int reltop, int hres, int vres);
	void SetScale();
	void BeginStatusBar(int resW, int resH, int relTop, bool forceScaled = false);
	void BeginHUD(int resW, int resH, double alpha, bool forceScaled = false);
	TVector2<double> GetHUDScale() const { return SBarScale; }
	void StatusbarToRealCoords(double &x, double &y, double &w, double &h) const;
	void TransformRect(double &x, double &y, double &w, double &h, int flags = 0) const;
	void DrawGraphic(FTextureID texture, double x, double y, int flags, double alpha, double boxwidth, double boxheight, double scaleX, double scaleY,
		int style, uint32 color, int translation, double clipwidth);
	void DrawGraphic(FTexture *tex, double x, double y, int flags, double alpha, double boxwidth, double boxheight, double scaleX, double scaleY,
		int style, uint32 color, int translation, double clipwidth);
	void DrawString(FFont *font, const FString &text, double x, double y, int flags, double alpha, int translation, int spacing, int monospacing,
		int shadowX, int shadowY, double scaleX, double scaleY, int style);
	void Fill(uint32 color, double x, double y, double w, double h, int flags = 0);
	void SetClipRect(double x, double y, double w, double h, int flags = 0);
};

#endif // ZX_STATUSBARCORE_H
