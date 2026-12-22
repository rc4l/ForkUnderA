// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] How a mod restyles the menu tab bar through FUAHEADR lumps, parsed and applied with no engine types.

#ifndef ZX_HEADERSTYLE_COMPUTE_H
#define ZX_HEADERSTYLE_COMPUTE_H

#include "features/global-header/computation/globalheader_compute.h"
#include "features/global-header/computation/headerreach_compute.h"
#include "features/updater/computation/promptpanel_compute.h"

#include <string>

namespace zx
{

// [Doruk-Aksoy] One pill state's gradient and the font colour range its label is drawn in.
struct HeaderPillLook
{
	PanelColor top;
	PanelColor bottom;
	std::string text;
};

// [Doruk-Aksoy] Everything about the bar a FUAHEADR lump can change; empty strings mean the engine's own choice.
struct HeaderStyle
{
	int zoomPercent;
	std::string font;

	PanelColor barTop;
	PanelColor barBottom;
	PanelColor edge;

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
};

// [Doruk-Aksoy] The look the bar shipped with, before any lump.
HeaderStyle ComputeDefaultHeaderStyle();

// [Doruk-Aksoy] Where a lump stopped parsing, with the 1-based line it stopped on.
struct HeaderStyleError
{
	int line;
	std::string message;

	HeaderStyleError() : line(0) {}
};

// [Doruk-Aksoy] Applies one lump onto `style`, leaving it untouched and filling `err` when the lump is malformed.
bool ComputeApplyHeaderStyle(const std::string &text, HeaderStyle &style, HeaderStyleError &err);

// [Doruk-Aksoy] The bar's metrics grown so a pill holds a label in a font `fontHeight` tall, at the style's zoom.
HeaderMetrics ComputeStyledHeaderMetrics(const HeaderStyle &style, int fontHeight);

// [Doruk-Aksoy] A pill's gradient: lit wins over raised (hover or keyboard), and a reach tint recolours it.
void ComputeHeaderPillColors(const HeaderStyle &style, bool lit, bool raised, ReachTint tint,
	PanelColor &top, PanelColor &bottom);

// [Doruk-Aksoy] The colour range name a pill's label is drawn in.
const std::string &ComputeHeaderPillTextColor(const HeaderStyle &style, bool lit, bool raised, bool enabled);

// [Doruk-Aksoy] A tab's label: the lump's text when it gave one, otherwise the engine's.
std::string ComputeHeaderTabLabel(const HeaderStyle &style, int tab, bool disconnect, const std::string &engineLabel);

} // namespace zx

#endif // ZX_HEADERSTYLE_COMPUTE_H
