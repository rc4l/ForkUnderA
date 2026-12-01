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

PartLook ComputeInheritPart(const PartLook &to, const PartLook &from)
{
	const long long kUnit = 65536;
	PartLook out = to;
	if (out.texture == 0) out.texture = from.texture;
	if (out.xoffset == 0) out.xoffset = from.xoffset;
	if (out.yoffset == 0) out.yoffset = from.yoffset;
	if (out.xscale == kUnit && from.xscale != 0) out.xscale = from.xscale;
	if (out.yscale == kUnit && from.yscale != 0) out.yscale = from.yscale;
	return out;
}

bool ComputeSelfLinkAllowed(bool ceilingControl, bool linksFloor, bool linksCeiling)
{
	return ceilingControl ? !linksCeiling : !linksFloor;
}

bool ComputeStopRemoves(int arg, bool hexenGame)
{
	if (arg == 1)
		return false;
	if (arg == 2)
		return true;
	return hexenGame;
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
