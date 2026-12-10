// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/zscript/computation/scriptdrawtags_compute.h"

#include <iterator>

namespace zs {

namespace {

constexpr ScriptDrawTag P(unsigned fua) { return { fua, ScriptTagKind::Plain }; }
constexpr ScriptDrawTag Skip() { return { 0, ScriptTagKind::Skip }; }

// [rc4l] Indexed by UZDoom's tag counted from its DTA_Base, in the order base.zs's DrawTextureTags declares them.
const ScriptDrawTag Tags[] = {
	Skip(),                                   // DTA_Base
	P(kFuaDestWidth), P(kFuaDestHeight), P(kFuaAlpha), P(kFuaFillColor),
	{ kFuaTranslation, ScriptTagKind::Translation },   // DTA_TranslationIndex
	P(kFuaAlphaChannel), P(kFuaClean), P(kFua320x200), P(kFuaBottom320x200), P(kFuaCleanNoMove), P(kFuaCleanNoMove_1),
	P(kFuaFlipX), P(kFuaShadowColor), P(kFuaShadowAlpha), P(kFuaShadow), P(kFuaVirtualWidth), P(kFuaVirtualHeight),
	P(kFuaTopOffset), P(kFuaLeftOffset), P(kFuaCenterOffset), P(kFuaCenterBottomOffset), P(kFuaWindowLeft), P(kFuaWindowRight),
	P(kFuaClipTop), P(kFuaClipBottom), P(kFuaClipLeft), P(kFuaClipRight), P(kFuaMasked), P(kFuaHUDRules),
	Skip(),                                   // DTA_HUDRulesC
	P(kFuaKeepRatio), P(kFuaRenderStyle), P(kFuaColorOverlay),
	Skip(), Skip(), Skip(),                   // DTA_Internal1, DTA_Internal2, DTA_Desaturate
	P(kFuaFullscreen), P(kFuaDestWidthF), P(kFuaDestHeightF), P(kFuaTopOffsetF), P(kFuaLeftOffsetF), P(kFuaVirtualWidthF),
	P(kFuaVirtualHeightF), P(kFuaWindowLeftF), P(kFuaWindowRightF), P(kFuaTextLen), P(kFuaCellX), P(kFuaCellY),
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
