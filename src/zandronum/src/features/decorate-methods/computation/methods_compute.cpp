// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-methods/computation/methods_compute.h"

#include <climits>
#include <cmath>
#include <cstdint>

namespace zx { namespace decoratemethods {

namespace {

const double kPi = 3.14159265358979323846;
const double kEqualEpsilon = 1. / 65536;	// [Doruk-Aksoy] uzdoom's EQUAL_EPSILON.

} // namespace

bool ComputeInFov(double angleTo, double yaw, double fov)
{
	if (fov <= 0)
		return true;
	double diff = std::fmod(angleTo - yaw, 360.);
	if (diff > 180)
		diff -= 360;
	else if (diff < -180)
		diff += 360;
	return std::fabs(diff) <= fov;
}

bool ComputeRoughFrontKeeps(double dx, double dy, double yaw)
{
	const double rad = yaw * (kPi / 180);
	const double lineDx = -std::sin(rad), lineDy = -std::cos(rad);
	return dy * lineDx - dx * lineDy <= kEqualEpsilon;
}

double ComputePitchFromVel(double vx, double vy, double vz)
{
	return -std::atan2(vz, std::sqrt(vx * vx + vy * vy)) * (180 / kPi);
}

int ComputeTicsToSeconds(int tics)
{
	return tics / 35;
}

int ComputeBam(double degrees)
{
	const double bams = std::nearbyint(degrees * (double(0x40000000) / 90.));
	return int(std::uint32_t(std::int64_t(bams)));
}

int ComputeMorphTics(int unmorphTime, int levelTime)
{
	if (unmorphTime <= 0)
		return unmorphTime;
	return unmorphTime > levelTime ? unmorphTime - levelTime : 0;
}

double ComputeDeathHeight(double height, bool fire, double burnHeight, double deathHeight)
{
	double meta = fire ? burnHeight : -1;
	if (meta < 0)
		meta = deathHeight;
	return meta < 0 ? height * 0.25 : meta;
}

double ComputeCameraHeight(double cameraHeight, double height)
{
	return cameraHeight == double(INT_MIN) ? height / 2 : cameraHeight;
}

int ComputeSkillPropertyIndex(int uzdoom, const int *ours, size_t count)
{
	return uzdoom >= 0 && size_t(uzdoom) < count ? ours[uzdoom] : -1;
}

int ComputeApplyFactors(int damage, const double *typed, const double *fallback)
{
	const double *factor = typed != nullptr ? typed : fallback;
	return factor == nullptr || *factor < 0 ? damage : int(damage * *factor);
}

ChangeSide ComputeChangeSide(bool ownWeapon, bool clientNotHandled)
{
	const ChangeSide side = { ownWeapon || !clientNotHandled, !ownWeapon };
	return side;
}

int ComputeGiveAmount(bool givecheat, int amount, int maxAmount)
{
	return givecheat && maxAmount < amount ? maxAmount : amount;
}

bool ComputeTakeSpares(bool notakeinfinite, bool infiniteAmmo, bool isAmmo)
{
	return notakeinfinite && infiniteAmmo && isAmmo;
}

bool ComputeTakeResult(bool fromdecorate, bool spared, int heldAmount)
{
	return fromdecorate && !spared && heldAmount > 0;
}

LateClassVerdict ComputeLateClassVerdict(bool found, bool compatible)
{
	if (!found)
		return kLateUnknown;
	return compatible ? kLateKnown : kLateIncompatible;
}

double ComputeNsPerCall(double elapsedNs, int calls)
{
	return calls > 0 ? elapsedNs / calls : 0;
}

}} // namespace zx::decoratemethods
