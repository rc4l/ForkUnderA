// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/line-specials/computation/automap_compute.h"

namespace zx { namespace linespecials {

bool ComputeAutomapStyleKnown(int style)
{
	return style >= 0 && style < AMLS_COUNT;
}

bool ComputeAutomapStyleDrawn(int style, int amCheat)
{
	if (style <= AMLS_Default || style >= AMLS_COUNT || style == AMLS_UnexploredSecret || style == AMLS_Portal)
		return false;
	return amCheat == 0 || amCheat >= 4;
}

AutomapFlagChange ComputeAutomapFlagChange(int setArg, int clearArg, const unsigned (&flags)[4])
{
	AutomapFlagChange change = { 0, 0 };
	for (int i = 0; i < 4; i++, setArg >>= 1, clearArg >>= 1)
	{
		if (setArg & 1) change.set |= flags[i];
		if (clearArg & 1) change.clear |= flags[i];
	}
	return change;
}

}} // namespace zx::linespecials
