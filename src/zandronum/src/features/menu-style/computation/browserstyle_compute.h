// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] How a mod restyles the online menu through FUABROWS lumps: every colour it draws has a name in one table, parsed and applied with no engine types.

#ifndef ZX_BROWSERSTYLE_COMPUTE_H
#define ZX_BROWSERSTYLE_COMPUTE_H

#include "features/menu-style/computation/stylelump_compute.h"
#include "features/updater/computation/promptpanel_compute.h"

#include <string>
#include <vector>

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

// [Doruk-Aksoy] Every short label a lump can reword, in the table's order.
enum class SkinLabel
{
	Multiplayer, Host, Public, Private, Presets, Custom, New, Server, Players, Ping, Looking, NoServers, Join,
	Cancel, Refresh, Checking, Pick, PlayNow, StopServer, SwitchServer, Back, Settings, Copy, Create, Edit,
	Delete, Iwad, ChooseIwad, Flags, Maps, Gameplay, ServerSettings, Done, Reset, SelectAll, DeselectAll, Save,
	SaveSetup, Confirm, Replace,
	Count
};

// [Doruk-Aksoy] Every picture drawn beside a server's row, in the table's order.
enum class SkinIcon { Locked, Players, PingGood, PingFair, PingPoor, PingUnknown, Count };

enum class SkinSound { Move, Choose, Back, Clear, Refuse, Count };

// [Doruk-Aksoy] Where the server list and the selected server's details stand; classic also leaves out the panels and takes the main menu's cursor.
enum class BrowserLayout { Split, Stacked, Classic };

const int kSkinParts = static_cast<int>(SkinPart::Count);
const int kSkinTints = static_cast<int>(SkinTint::Count);
const int kSkinInks = static_cast<int>(SkinInk::Count);
const int kSkinLabels = static_cast<int>(SkinLabel::Count);
const int kSkinIcons = static_cast<int>(SkinIcon::Count);
const int kSkinSounds = static_cast<int>(SkinSound::Count);

struct SkinPartLook
{
	PanelColor top;
	PanelColor bottom;
	std::string text;
};

// [Doruk-Aksoy] Everything a FUABROWS lump can change; an empty font means the engine's own, an empty ink follows another, and an unnamed picture is not drawn.
struct BrowserStyle
{
	std::string font;
	std::string titleFont;
	int cornerPercent;

	BrowserLayout layout;
	std::string listFont;  // the server list's rows, empty for the layout's own
	int rowHeight;         // 0 to follow the rows' font

	SkinPartLook parts[kSkinParts];
	StyleTint tints[kSkinTints];
	std::string inks[kSkinInks];

	StylePicture partPictures[kSkinParts];
	StylePicture tintPictures[kSkinTints];
	std::string backdrop;
	BackdropFit backdropFit;
	std::string title;
	std::string icons[kSkinIcons];

	std::string labels[kSkinLabels];
	std::string sounds[kSkinSounds];
};

// [Doruk-Aksoy] The look the menu shipped with, before any lump.
BrowserStyle ComputeDefaultBrowserStyle();

// [Doruk-Aksoy] Applies one lump onto `style`, leaving it untouched and filling `err` when the lump is malformed.
bool ComputeApplyBrowserStyle(const std::string &text, BrowserStyle &style, StyleLumpError &err);

// [Doruk-Aksoy] A text colour's name, the one it follows when the style leaves it empty.
const std::string &ComputeSkinInkColor(const BrowserStyle &style, SkinInk ink);

// [Doruk-Aksoy] Whether a part has text of its own, so whether `text` may be set on it.
bool ComputeSkinPartHasText(SkinPart part);

// [Doruk-Aksoy] The picture drawn in place of a shape's gradient, its own or the one of the state it comes from (hot from normal), or NULL.
const StylePicture *ComputeSkinPartPicture(const BrowserStyle &style, SkinPart part);

// [Doruk-Aksoy] Whether a flat colour may be drawn as a picture, which lines and shades may not.
bool ComputeSkinTintTakesPicture(SkinTint tint);

// [Doruk-Aksoy] The same choice for a flat colour.
const StylePicture *ComputeSkinTintPicture(const BrowserStyle &style, SkinTint tint);

// [Doruk-Aksoy] Every picture name in the style, for checking that each one is loaded.
std::vector<std::string *> ComputeSkinPictureNames(BrowserStyle &style);

// [Doruk-Aksoy] The names a lump writes sounds by, for a report about one.
const char *ComputeSkinSoundKey(SkinSound sound);

// [Doruk-Aksoy] The font of the server list's rows, the layout's own when the style names none; empty means the menu's text font.
std::string ComputeListFontName(const BrowserStyle &style);

// [Doruk-Aksoy] Whether the layout leaves a panel out, which it does until a lump gives the panel a colour or a picture.
bool ComputeSkinPartHidden(const BrowserStyle &style, SkinPart part);

// [Doruk-Aksoy] Whether the layout's cursor is the main menu's, which it is until a lump gives the glow a colour or a picture.
bool ComputeSkinTakesMenuCursor(const BrowserStyle &style);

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
