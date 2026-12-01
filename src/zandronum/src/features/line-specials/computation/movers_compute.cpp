// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/line-specials/computation/movers_compute.h"

namespace zx { namespace linespecials {

CrushMode ComputeCrushMode(int arg, bool hexenGame, bool withSlowdown)
{
	static const CrushMode map[] = { kCrushDoom, kCrushHexen, kCrushSlowdown };
	if (arg >= 1 && arg <= 3)
		return map[arg - 1];
	if (hexenGame)
		return kCrushHexen;
	return withSlowdown ? kCrushSlowdown : kCrushDoom;
}

bool ComputeCrushSlowdown(int crushmode, bool bothSpeedsOneUnit)
{
	return crushmode == kCrushSlowdown || bothSpeedsOneUnit;
}

bool ComputeCrusherSpeedsSlow(int dnspeed, int upspeed)
{
	return dnspeed <= 24 && upspeed <= 24;
}

bool ComputeCrushStopsMove(int crush, bool hexencrush, bool lastStep, bool landsOnDest)
{
	return crush < 0 || hexencrush || (lastStep && !landsOnDest);
}

StairCrush ComputeStairCrush(int flags, bool firstStep, bool speedFourUnits)
{
	if (firstStep && (flags & kStairCrush))
		return { 10, true };
	if (!(flags & kStairUseSpecials) && speedFourUnits)
		return { 10, false };
	return { -1, false };
}

}} // namespace zx::linespecials
