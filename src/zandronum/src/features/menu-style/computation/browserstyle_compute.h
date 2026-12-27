// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] How a mod restyles the online menu through FUABROWS lumps: every colour it draws has a name in one table, parsed and applied with no engine types.

#ifndef ZX_BROWSERSTYLE_COMPUTE_H
#define ZX_BROWSERSTYLE_COMPUTE_H

#include "features/menu-style/computation/stylelump_compute.h"
#include "features/updater/computation/promptpanel_compute.h"

#include <string>

namespace zx
{

// [Doruk-Aksoy] Every filled shape, a gradient and the colour of the text on it, in the table's order.
enum class SkinPart
{
	PanelMain, PanelHost, PanelDetail, PanelDialog, PanelPopup,
	TabNormal, TabHot, TabLit,
	ButtonNormal, ButtonHot,
	ButtonWarn, ButtonWarnHot, ButtonWarnHeld,
	ButtonCool, ButtonCoolHot,
	ButtonGo, ButtonGoHot,
	ButtonJoin, ButtonJoinHot, ButtonJoinHeld,
	RefreshNormal, RefreshHot, RefreshBusy,
	FieldNormal, FieldHot, FieldFocus, FieldDialog,
	ChoiceNormal, ChoiceHot, ChoiceLit, ChoiceLitHot,
	OptionNormal, OptionHot, OptionLit, OptionLocked,
	RowButtonNormal, RowButtonHot, RowButtonDisabled,
	FoldNormal, FoldHot, FoldOpen, FoldOpenHot,
	StepNormal, StepDisabled,
	StripBack, StripFill, StripReady,
	Count
};

// [Doruk-Aksoy] Every flat colour, in the table's order.
enum class SkinTint
{
	ShadePopup, ShadePicker, ShadeDialog,
	TooltipBack, TooltipEdge,
	RuleHeader, RuleSection,
	ScrollTrack, ScrollThumb, ScrollHostTrack, ScrollHostThumb,
	RowHover, RowSelected, RowLive, RowLiveSelected,
	HostRowSelected, HostRowLive, HostRowLiveSelected,
	FileRowHover, FileRowSelected,
	FieldCaret, FieldSelection,
	MarkRing, MarkOn, MarkOff,
	DotOn, DotHalo, DotOff, DotLockedOn, DotLockedOff,
	SliderTrack, SliderFill, SliderKnob, SliderKnobHot,
	RegistryGood, RegistryWarn, RegistryBad, RegistryPending,
	StripEdge, StripSheen, StripHead,
	Glow,
	Count
};

// [Doruk-Aksoy] Every text colour not tied to one shape, in the table's order.
enum class SkinInk
{
	Bright, Normal, Dim, Heading, Good, Warn, Bad,
	Columns, Server, Live, Full, Unjoinable,
	PingGood, PingFair, PingPoor, PingUnknown,
	Prompt, Loading, Refused, Unreachable,
	TipTitle, TipText,
	Count
};

const int kSkinParts = static_cast<int>(SkinPart::Count);
const int kSkinTints = static_cast<int>(SkinTint::Count);
const int kSkinInks = static_cast<int>(SkinInk::Count);

struct SkinPartLook
{
	PanelColor top;
	PanelColor bottom;
	std::string text;
};

// [Doruk-Aksoy] Everything a FUABROWS lump can change; an empty font means the engine's own, and an empty ink follows another.
struct BrowserStyle
{
	std::string font;
	std::string titleFont;
	int cornerPercent;

	SkinPartLook parts[kSkinParts];
	StyleTint tints[kSkinTints];
	std::string inks[kSkinInks];
};

// [Doruk-Aksoy] The look the menu shipped with, before any lump.
BrowserStyle ComputeDefaultBrowserStyle();

// [Doruk-Aksoy] Applies one lump onto `style`, leaving it untouched and filling `err` when the lump is malformed.
bool ComputeApplyBrowserStyle(const std::string &text, BrowserStyle &style, StyleLumpError &err);

// [Doruk-Aksoy] A text colour's name, the one it follows when the style leaves it empty.
const std::string &ComputeSkinInkColor(const BrowserStyle &style, SkinInk ink);

// [Doruk-Aksoy] Whether a part has text of its own, so whether `text` may be set on it.
bool ComputeSkinPartHasText(SkinPart part);

// [Doruk-Aksoy] A corner radius at the style's `corners` percentage.
int ComputeStyledRadius(const BrowserStyle &style, int radius);

// [Doruk-Aksoy] Whether a font this tall fits rows laid out for `limit`, which the game's own font may already pass.
bool ComputeStyleFontFits(int height, int limit, int shippedHeight);

// [Doruk-Aksoy] What a button is for, which picks its colours.
enum class SkinButton { Neutral, Warn, Cool, Go, Join };

SkinPart ComputeButtonPart(SkinButton button, bool hot, bool held);
SkinPart ComputeTabPart(bool lit, bool hot);
SkinPart ComputeRefreshPart(bool busy, bool hot);
SkinPart ComputeFieldPart(bool focused, bool hot);
SkinPart ComputeChoicePart(bool chosen, bool hot);
SkinPart ComputeOptionPart(bool on, bool hot, bool locked);
SkinPart ComputeRowButtonPart(bool enabled, bool hot);
SkinPart ComputeFoldPart(bool open, bool hot);

// [Doruk-Aksoy] The dot inside an option pill.
SkinTint ComputeOptionDot(bool on, bool locked);

// [Doruk-Aksoy] The band behind a row, in the server list or in the hosting catalogue (`host`).
SkinTint ComputeRowTint(bool host, bool live, bool selected);

} // namespace zx

#endif // ZX_BROWSERSTYLE_COMPUTE_H
