// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/bounce/computation/bounce_compute.h"

#include <cmath>

namespace zx { namespace bounce {

double ComputeBouncePitch(double velX, double velY, double velZ)
{
	return -std::atan2(velZ, std::sqrt(velX * velX + velY * velY)) * (180.0 / 3.14159265358979323846);
}

namespace {
const double kPi = 3.14159265358979323846;
const double kUnit = 65536.0;
}

double ComputeBounceSpeed(int64_t velX, int64_t velY, int64_t factorRaw)
{
	return std::hypot(static_cast<double>(velX), static_cast<double>(velY)) * (static_cast<double>(factorRaw) / kUnit);
}

double ComputeWallBounceSpeed(int64_t velX, int64_t velY, int64_t factorRaw)
{
	const double speed = ComputeBounceSpeed(velX, velY, factorRaw);
	return speed < kUnit ? 2 * kUnit : speed;
}

RawVector ComputeAlongAngle(double lengthRaw, double angle)
{
	return RawVector{ std::llround(lengthRaw * std::cos(angle)), std::llround(lengthRaw * std::sin(angle)) };
}

double ComputeAngleTo(int64_t fromX, int64_t fromY, int64_t toX, int64_t toY)
{
	return std::atan2(static_cast<double>(toY - fromY), static_cast<double>(toX - fromX));
}

double ComputeWallBounceAngle(int64_t lineDx, int64_t lineDy, bool backSide, int64_t velX, int64_t velY)
{
	const double lineAngle = std::atan2(static_cast<double>(lineDy), static_cast<double>(lineDx)) + (backSide ? kPi : 0.0);
	return 2 * lineAngle - std::atan2(static_cast<double>(velY), static_cast<double>(velX));
}

uint32_t ComputeAngleToBam(double angle)
{
	const double turns = angle / (2 * kPi);
	return static_cast<uint32_t>(static_cast<int64_t>(std::llround((turns - std::floor(turns)) * 4294967296.0)));
}

double ComputeDegrees(int degrees)
{
	return degrees * (kPi / 180.0);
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
