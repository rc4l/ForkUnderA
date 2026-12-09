// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/bounce/computation/bounce_compute.h"

#include <cmath>

namespace zx { namespace bounce {

double ComputeBouncePitch(double velX, double velY, double velZ)
{
	return -std::atan2(velZ, std::sqrt(velX * velX + velY * velY)) * (180.0 / 3.14159265358979323846);
}

int64_t ComputeBounceSpeedXY(int64_t velX, int64_t velY)
{
	return static_cast<int64_t>(std::sqrt(static_cast<double>(velX) * static_cast<double>(velX) + static_cast<double>(velY) * static_cast<double>(velY)));
}

bool ComputeBounceSpent(int &bouncecount)
{
	return bouncecount > 0 && --bouncecount == 0;
}

bool ComputeTriesWallBounce(int bounceFlags)
{
	return (bounceFlags & (ZX_BOUNCE_Walls | ZX_BOUNCE_Floors | ZX_BOUNCE_Ceilings)) != 0;
}

bool ComputeBouncesOffPlane(int bounceFlags, bool ceiling)
{
	return (bounceFlags & (ceiling ? ZX_BOUNCE_Ceilings : ZX_BOUNCE_Floors)) != 0;
}

OnTop ComputeOnTopResult(bool bounced, bool isMissile, bool ripsThrough)
{
	if (bounced)
		return OnTop::Bounced;
	if (!isMissile)
		return OnTop::Land;
	return ripsThrough ? OnTop::RipThrough : OnTop::Explode;
}

double ComputeHeadOn(double lineDx, double lineDy, double velX, double velY)
{
	const double length = std::sqrt(lineDx * lineDx + lineDy * lineDy);
	return length > 0 ? std::fabs(lineDx * velY - lineDy * velX) / length : 0;
}

bool ComputeKeepsRefusedLine(bool haveOne, double keptHeadOn, double headOn)
{
	return !haveOne || headOn > keptHeadOn;
}

bool ComputeClientLeavesActorsToServer(bool serverOwned, bool isMissile, int bounceFlags)
{
	return serverOwned && isMissile && bounceFlags != 0;
}

}}
