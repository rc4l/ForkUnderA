// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] How a mod restyles the menu tab bar through FUAHEADR lumps, parsed and applied with no engine types.

#ifndef ZX_HEADERSTYLE_COMPUTE_H
#define ZX_HEADERSTYLE_COMPUTE_H

#include "features/global-header/computation/globalheader_compute.h"
#include "features/global-header/computation/headerreach_compute.h"
#include "features/menu-style/computation/menupanel_compute.h"
#include "features/menu-style/computation/stylelump_compute.h"
#include "features/updater/computation/promptpanel_compute.h"

#include <string>

namespace zx
{

// [Doruk-Aksoy] One pill state's gradient, the font colour range its label is drawn in, and its pictures in three slices.
struct HeaderPillLook
{
	PanelColor top;
	PanelColor bottom;
	std::string text;

	std::string left;
	std::string middle;
	std::string right;
};

// [Doruk-Aksoy] A tab's own pictures, drawn in place of its label: the base one sizes the pill, the others replace it when hot or lit.
struct HeaderTabPictures
{
	std::string base;
	std::string hot;
	std::string lit;
};

// [Doruk-Aksoy] Everything about the bar a FUAHEADR lump can change; empty strings mean the engine's own choice.
struct HeaderStyle
{
	bool visible;
	int zoomPercent;
	std::string font;

	PanelColor barTop;
	PanelColor barBottom;
	PanelColor edge;
	std::string barPicture;
	bool barTile;

	HeaderPillLook normal;
	HeaderPillLook hot;
	HeaderPillLook lit;
	std::string disabledText;

	std::string tipFont;
	PanelColor tipBack;
	PanelColor tipEdge;
	std::string tipTitle;
	std::string tipText;

	bool reachTint;
	PanelColor reachOnline;
	PanelColor reachLan;
	PanelColor reachOffline;

	std::string labels[kHeaderTabCount];
	std::string disconnectLabel;

	HeaderTabPictures pictures[kHeaderTabCount];
	std::string disconnectPicture;
};

// [Doruk-Aksoy] The look the bar shipped with, before any lump.
HeaderStyle ComputeDefaultHeaderStyle();

typedef StyleLumpError HeaderStyleError;

// [Doruk-Aksoy] Applies one lump onto `style`, leaving it untouched and filling `err` when the lump is malformed.
bool ComputeApplyHeaderStyle(const std::string &text, HeaderStyle &style, HeaderStyleError &err);

// [Doruk-Aksoy] The bar's metrics grown so a pill holds its tallest label, text or picture, `contentHeight` tall, at the style's zoom.
HeaderMetrics ComputeStyledHeaderMetrics(const HeaderStyle &style, int contentHeight);

// [Doruk-Aksoy] How far the menus move down to clear the bar, none when the style hides it.
int ComputeStyledMenuClearance(const HeaderStyle &style, const HeaderMetrics &m);

// [Doruk-Aksoy] What the prompts and panel menus draw in: the bar's colours at the panels' own opacity once a lump changes them, and the lit pill's text colour.
MenuPanelLook ComputeHeaderPanelLook(const HeaderStyle &style, const MenuPanelLook &shipped);

// [Doruk-Aksoy] A pill's gradient: lit wins over raised (hover or keyboard), and a reach tint recolours it.
void ComputeHeaderPillColors(const HeaderStyle &style, bool lit, bool raised, ReachTint tint,
	PanelColor &top, PanelColor &bottom);

// [Doruk-Aksoy] The colour range name a pill's label is drawn in.
const std::string &ComputeHeaderPillTextColor(const HeaderStyle &style, bool lit, bool raised, bool enabled);

// [Doruk-Aksoy] A tab's label: the lump's text when it gave one, otherwise the engine's.
std::string ComputeHeaderTabLabel(const HeaderStyle &style, int tab, bool disconnect, const std::string &engineLabel);

// [Doruk-Aksoy] The pill state whose pictures draw this pill, falling back to normal's, or NULL when the pill is a gradient.
const HeaderPillLook *ComputeHeaderPillPictures(const HeaderStyle &style, bool lit, bool raised);

// [Doruk-Aksoy] The picture drawn in place of a tab's label for this state, or empty for its text.
std::string ComputeHeaderTabPicture(const HeaderStyle &style, int tab, bool disconnect, bool lit, bool raised);

// [Doruk-Aksoy] The picture that sizes a tab's pill, or empty when the tab is sized by its text.
std::string ComputeHeaderTabSizingPicture(const HeaderStyle &style, int tab, bool disconnect);

// [Doruk-Aksoy] A pill cut into end caps kept at their aspect ratio and a middle stretched between them.
struct HeaderSlices
{
	HeaderRect left;
	HeaderRect middle;
	HeaderRect right;
};

// [Doruk-Aksoy] Slices `r` for caps `leftW`x`leftH` and `rightW`x`rightH` (0 for none); caps wider than the pill share it.
HeaderSlices ComputeHeaderPillSlices(const HeaderRect &r, int leftW, int leftH, int rightW, int rightH);

// [Doruk-Aksoy] How wide one tile of a `texW`x`texH` picture is when tiled across a bar `barH` tall, never under 1.
int ComputeHeaderTileWidth(int texW, int texH, int barH);

} // namespace zx

#endif // ZX_HEADERSTYLE_COMPUTE_H
