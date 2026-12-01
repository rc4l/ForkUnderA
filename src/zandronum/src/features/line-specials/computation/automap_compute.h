// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] UZDoom's automap line specials: which flags Line_SetAutomapFlags sets and clears, and which of a line's styles the automap draws.

#ifndef ZX_LINESPECIALS_AUTOMAP_COMPUTE_H
#define ZX_LINESPECIALS_AUTOMAP_COMPUTE_H

namespace zx { namespace linespecials {

// [Doruk-Aksoy] UZDoom's AutomapLineStyle, the colour a line is drawn in whatever it is, Default leaving it to its kind.
enum AutomapLineStyle
{
	AMLS_Default,
	AMLS_OneSided,
	AMLS_TwoSided,
	AMLS_FloorDiff,
	AMLS_CeilingDiff,
	AMLS_ExtraFloor,
	AMLS_Special,
	AMLS_Secret,
	AMLS_NotSeen,
	AMLS_Locked,
	AMLS_IntraTeleport,
	AMLS_InterTeleport,
	AMLS_UnexploredSecret,
	AMLS_Portal,

	AMLS_COUNT
};

// [Doruk-Aksoy] Whether Line_SetAutomapStyle takes `style`, which UZDoom refuses outside its styles.
bool ComputeAutomapStyleKnown(int style);

// [Doruk-Aksoy] Whether the automap draws a mapped line in its style: one with a colour of ours (no unexplored-secret or portal colour yet), and no cheat showing the map's own colours.
bool ComputeAutomapStyleDrawn(int style, int amCheat);

struct AutomapFlagChange
{
	unsigned set;
	unsigned clear;
};

// [Doruk-Aksoy] Line_SetAutomapFlags' set and clear arguments, bit i of each standing for flags[i] (UZDoom's secret, don't draw, mapped, revealed).
AutomapFlagChange ComputeAutomapFlagChange(int setArg, int clearArg, const unsigned (&flags)[4]);

}} // namespace zx::linespecials

#endif
