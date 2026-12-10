// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] A script draw's tags, numbered as UZDoom numbers them in the library's DrawTextureTags, as FUA's 2D parser reads them.
#ifndef ZS_SCRIPTDRAWTAGS_COMPUTE_H
#define ZS_SCRIPTDRAWTAGS_COMPUTE_H

namespace zs {

// [rc4l] FUA's draw tags (v_video.h) counted from its DTA_Base, which the glue holds to the engine's enum.
enum FuaDrawTag : unsigned
{
	kFuaDestWidth = 1, kFuaDestHeight, kFuaAlpha, kFuaFillColor, kFuaTranslation, kFuaAlphaChannel, kFuaClean, kFua320x200,
	kFuaBottom320x200, kFuaCleanNoMove, kFuaCleanNoMove_1, kFuaScaleYNoMove, kFuaFlipX, kFuaShadowColor, kFuaShadowAlpha,
	kFuaShadow, kFuaVirtualWidth, kFuaVirtualHeight, kFuaTopOffset, kFuaLeftOffset, kFuaCenterOffset, kFuaCenterBottomOffset,
	kFuaWindowLeft, kFuaWindowRight, kFuaClipTop, kFuaClipBottom, kFuaClipLeft, kFuaClipRight, kFuaMasked, kFuaHUDRules,
	kFuaKeepRatio, kFuaRenderStyle, kFuaColorOverlay, kFuaBilinearFilter, kFuaSpecialColormap, kFuaColormapStyle, kFuaFullscreen,
	kFuaDestWidthF, kFuaDestHeightF, kFuaTopOffsetF, kFuaLeftOffsetF, kFuaVirtualWidthF, kFuaVirtualHeightF, kFuaWindowLeftF,
	kFuaWindowRightF, kFuaTextLen, kFuaCellX, kFuaCellY,
};

// [rc4l] How a script tag's value reaches FUA's parser: as it is, a translation number as its table, a legacy render style as a style, or consumed and dropped.
enum class ScriptTagKind { Plain, Translation, LegacyStyle, Skip };

struct ScriptDrawTag
{
	unsigned fua;   // [rc4l] FUA's tag counted from its DTA_Base, 0 for a skipped one
	ScriptTagKind kind = ScriptTagKind::Plain;
};

// [rc4l] The FUA tag for a script tag counted from UZDoom's DTA_Base; a tag FUA cannot draw, or no tag, is skipped with its value.
ScriptDrawTag ComputeScriptDrawTag(unsigned scriptOffset);

// [rc4l] A script's alpha, a double, as the 16.16 int FUA's parser reads DTA_Alpha and DTA_ShadowAlpha as.
int ComputeScriptTagFixed(double value);

} // namespace zs

#endif // ZS_SCRIPTDRAWTAGS_COMPUTE_H
