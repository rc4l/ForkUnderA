// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/zscript/computation/scriptdrawtags_compute.h"

#include <iterator>

namespace zs {

namespace {

constexpr ScriptDrawTag Skip() { return { 0, ScriptTagKind::Skip }; }

// [rc4l] Indexed by UZDoom's tag counted from its DTA_Base, in the order base.zs's DrawTextureTags declares them.
const ScriptDrawTag Tags[] = {
	Skip(),                                   // DTA_Base
	{ kFuaDestWidth }, { kFuaDestHeight }, { kFuaAlpha }, { kFuaFillColor },
	{ kFuaTranslation, ScriptTagKind::Translation },   // DTA_TranslationIndex
	{ kFuaAlphaChannel }, { kFuaClean }, { kFua320x200 }, { kFuaBottom320x200 }, { kFuaCleanNoMove }, { kFuaCleanNoMove_1 },
	{ kFuaFlipX }, { kFuaShadowColor }, { kFuaShadowAlpha }, { kFuaShadow }, { kFuaVirtualWidth }, { kFuaVirtualHeight },
	{ kFuaTopOffset }, { kFuaLeftOffset }, { kFuaCenterOffset }, { kFuaCenterBottomOffset }, { kFuaWindowLeft }, { kFuaWindowRight },
	{ kFuaClipTop }, { kFuaClipBottom }, { kFuaClipLeft }, { kFuaClipRight }, { kFuaMasked }, { kFuaHUDRules },
	Skip(),                                   // DTA_HUDRulesC
	{ kFuaKeepRatio }, { kFuaRenderStyle }, { kFuaColorOverlay },
	Skip(), Skip(), Skip(),                   // DTA_Internal1, DTA_Internal2, DTA_Desaturate
	{ kFuaFullscreen }, { kFuaDestWidthF }, { kFuaDestHeightF }, { kFuaTopOffsetF }, { kFuaLeftOffsetF }, { kFuaVirtualWidthF },
	{ kFuaVirtualHeightF }, { kFuaWindowLeftF }, { kFuaWindowRightF }, { kFuaTextLen }, { kFuaCellX }, { kFuaCellY },
	Skip(), Skip(), Skip(), Skip(), Skip(), Skip(),   // DTA_Color, DTA_FlipY, DTA_SrcX, DTA_SrcY, DTA_SrcWidth, DTA_SrcHeight
	{ kFuaRenderStyle, ScriptTagKind::LegacyStyle },  // DTA_LegacyRenderStyle
};

} // namespace

ScriptDrawTag ComputeScriptDrawTag(unsigned scriptOffset)
{
	return scriptOffset < std::size(Tags) ? Tags[scriptOffset] : Skip();
}

int ComputeScriptTagFixed(double value)
{
	if (!(value > -32768.0)) return -32768 * 65536;
	if (value >= 32767.0) return 32767 * 65536;
	return int(value * 65536.0);
}

} // namespace zs
