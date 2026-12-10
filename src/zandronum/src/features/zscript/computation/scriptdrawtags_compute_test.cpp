// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/zscript/computation/scriptdrawtags_compute.h"

#include <gtest/gtest.h>
#include <cmath>

using namespace zs;

namespace {

// [rc4l] UZDoom's numbering, counted from DTA_Base in base.zs's DrawTextureTags.
enum { DestWidth = 1, Alpha = 3, TranslationIndex = 5, FlipX = 12, VirtualWidth = 16, HUDRules = 29, HUDRulesC = 30, KeepRatio = 31,
	ColorOverlay = 33, Desaturate = 36, Fullscreen = 37, DestHeightF = 39, CellY = 48, Color = 49, SrcHeight = 54, LegacyRenderStyle = 55,
	Internal3 = 56, ScaleX = 61, Localize = 75 };

} // namespace

TEST(ScriptDrawTags, TheSharedTagsTakeFuasNumbersPastWhereFuaInsertedItsOwn)
{
	EXPECT_EQ(kFuaDestWidth, ComputeScriptDrawTag(DestWidth).fua);
	EXPECT_EQ(kFuaAlpha, ComputeScriptDrawTag(Alpha).fua);
	// [rc4l] FUA has DTA_ScaleYNoMove before DTA_FlipX, so every tag from there on is one further along.
	EXPECT_EQ(kFuaFlipX, ComputeScriptDrawTag(FlipX).fua);
	EXPECT_EQ(13u, unsigned(kFuaFlipX));
	EXPECT_EQ(kFuaVirtualWidth, ComputeScriptDrawTag(VirtualWidth).fua);
	EXPECT_EQ(kFuaHUDRules, ComputeScriptDrawTag(HUDRules).fua);
	EXPECT_EQ(kFuaKeepRatio, ComputeScriptDrawTag(KeepRatio).fua);
	EXPECT_EQ(kFuaColorOverlay, ComputeScriptDrawTag(ColorOverlay).fua);
	EXPECT_EQ(kFuaFullscreen, ComputeScriptDrawTag(Fullscreen).fua);
	EXPECT_EQ(kFuaDestHeightF, ComputeScriptDrawTag(DestHeightF).fua);
	EXPECT_EQ(kFuaCellY, ComputeScriptDrawTag(CellY).fua);
	EXPECT_EQ(ScriptTagKind::Plain, ComputeScriptDrawTag(CellY).kind);
}

TEST(ScriptDrawTags, ATranslationNumberAndALegacyStyleConvertOnTheWay)
{
	EXPECT_EQ(kFuaTranslation, ComputeScriptDrawTag(TranslationIndex).fua);
	EXPECT_EQ(ScriptTagKind::Translation, ComputeScriptDrawTag(TranslationIndex).kind);
	EXPECT_EQ(kFuaRenderStyle, ComputeScriptDrawTag(LegacyRenderStyle).fua);
	EXPECT_EQ(ScriptTagKind::LegacyStyle, ComputeScriptDrawTag(LegacyRenderStyle).kind);
}

TEST(ScriptDrawTags, ATagFuaCannotDrawOrNoTagIsSkipped)
{
	for (unsigned tag : { 0u, unsigned(HUDRulesC), unsigned(Desaturate), unsigned(Color), unsigned(SrcHeight), unsigned(Internal3), unsigned(ScaleX), unsigned(Localize), 1000u })
	{
		EXPECT_EQ(ScriptTagKind::Skip, ComputeScriptDrawTag(tag).kind) << tag;
		EXPECT_EQ(0u, ComputeScriptDrawTag(tag).fua) << tag;
	}
}

TEST(ScriptDrawTags, AnAlphaBecomesSixteenSixteenAndStaysInAnInt)
{
	EXPECT_EQ(65536, ComputeScriptTagFixed(1.0));
	EXPECT_EQ(32768, ComputeScriptTagFixed(0.5));
	EXPECT_EQ(0, ComputeScriptTagFixed(0.0));
	EXPECT_EQ(-65536, ComputeScriptTagFixed(-1.0));
	EXPECT_EQ(32767 * 65536, ComputeScriptTagFixed(1e9));
	EXPECT_EQ(-32768 * 65536, ComputeScriptTagFixed(-1e9));
	EXPECT_EQ(-32768 * 65536, ComputeScriptTagFixed(std::nan("")));
}
