// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-methods/computation/actorchange_compute.h"

#include <cmath>

namespace zx { namespace decoratemethods {

namespace {

const double kRadiansPerDegree = 3.14159265358979323846 / 180;
const int kExpressionMask = int(0xC0000000u);
const int kExpressionTag = 0x40000000;
const int kLargestLiteral = 0x3FFFFFFF;
const int kSharedFloorCeilingFlags = 1 | 2 | 4 | 8;

} // namespace

double ComputeGivenOr(double v, double fallback)
{
	return v == kUnsetDouble ? fallback : v;
}

MethodVec3 ComputeVelFromAngle(double speed, double angle)
{
	const double a = angle * kRadiansPerDegree;
	const MethodVec3 vel = { speed * std::cos(a), speed * std::sin(a), 0 };
	return vel;
}

MethodVec3 ComputeVel3DFromAngle(double speed, double angle, double pitch)
{
	const double a = angle * kRadiansPerDegree, p = pitch * kRadiansPerDegree;
	const double cospitch = std::cos(p);
	const MethodVec3 vel = { speed * cospitch * std::cos(a), speed * cospitch * std::sin(a), speed * -std::sin(p) };
	return vel;
}

double ComputeSinkFloorClip(double floorclip, double height, double speed, bool *done)
{
	*done = floorclip >= height;
	return *done ? floorclip : floorclip + speed;
}

double ComputeRaiseFloorClip(double floorclip, double speed, bool *done)
{
	*done = true;
	if (floorclip <= 0)
		return floorclip;
	const double raised = floorclip - speed;
	*done = raised <= 0;
	return *done ? 0 : raised;
}

int ComputeLiteralDamage(int damage)
{
	return (damage & kExpressionMask) == kExpressionTag ? kLargestLiteral : damage;
}

bool ComputeUnmorphDue(int unmorphTime, int levelTime)
{
	return unmorphTime != 0 && unmorphTime <= levelTime;
}

bool ComputeDestroyRemoves(bool livePawn, bool mirror, bool heldItem)
{
	return !livePawn && !mirror && !heldItem;
}

long long ComputeFixedRaw(double units)
{
	return static_cast<long long>(std::floor(units * 65536. + 0.5));
}

int ComputeFloorCeilingFlags(int flags)
{
	return flags & kSharedFloorCeilingFlags;
}

}} // namespace zx::decoratemethods
