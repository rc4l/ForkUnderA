// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/acs-parity/computation/acsolder_compute.h"

#include <cmath>
#include <cstdint>

namespace zx { namespace acsparity {

namespace {

const double kPi = 3.14159265358979323846;

// [Doruk-Aksoy] UZDoom's RoundHalfEven: llrint under the default rounding, kept to 32 bits.
int32_t RoundHalfEven(double v)
{
	return static_cast<int32_t>(static_cast<uint32_t>(std::llrint(v)));
}

double AcsToRadians(int32_t angle)
{
	return angle * (90. / 16384) * (kPi / 180.);
}

} // namespace

bool ComputeIsWideSpecial(int32_t nextWord, int stacked)
{
	return stacked >= 5 && nextWord >= kFirstWideSpecial && nextWord <= kLastWideSpecial;
}

int32_t ComputeAcsFixedDiv(int32_t a, int32_t b)
{
	const uint32_t absA = static_cast<uint32_t>(a < 0 ? -static_cast<int64_t>(a) : a);
	const uint32_t absB = static_cast<uint32_t>(b < 0 ? -static_cast<int64_t>(b) : b);
	if ((absA >> (31 - 16)) >= absB)
		return (a ^ b) < 0 ? INT32_MIN : INT32_MAX;
	return static_cast<int32_t>((static_cast<int64_t>(a) * 65536) / b);
}

int32_t ComputeAcsSin(int32_t angle)
{
	return RoundHalfEven(std::sin(AcsToRadians(angle)) * 65536);
}

int32_t ComputeAcsCos(int32_t angle)
{
	return RoundHalfEven(std::cos(AcsToRadians(angle)) * 65536);
}

int32_t ComputeAcsVectorAngle(int32_t x, int32_t y)
{
	const double degrees = std::atan2(static_cast<double>(y), static_cast<double>(x)) * (180.0 / kPi);
	const uint32_t bam = static_cast<uint32_t>(std::llrint(degrees * (0x40000000 / 90.)));
	const double normalised = (90. / 0x40000000) * bam;
	return static_cast<int32_t>(normalised * (16384 / 90.0));
}

int32_t ComputeAcsWholeUnits(int64_t fixedRaw)
{
	return static_cast<int32_t>(fixedRaw / 65536);
}

uint32_t ComputeLineRepeatFlags(uint32_t flags, int repeat, uint32_t repeatBit)
{
	if (repeat > 0)
		return flags | repeatBit;
	if (repeat == 0)
		return flags & ~repeatBit;
	return flags;
}

bool ComputeAcsSpawnAllowed(bool isActor, bool isMonster, bool noMonsters)
{
	return isActor && !(isMonster && noMonsters);
}

uint32_t ComputeAcsByteAngle(int angle)
{
	return static_cast<uint32_t>(angle) << 24;
}

bool ComputeClearsItem(uint32_t itemFlags, uint32_t keepMask)
{
	return (itemFlags & keepMask) == 0;
}

bool ComputeDepletes(int amount, int by)
{
	return by < 1 || amount < 1 || by >= amount;
}

char ComputeHudLogColour(int color, int colorCount, int untranslated)
{
	return color >= 0 && color < colorCount && color != untranslated ? static_cast<char>('A' + color) : '-';
}

int64_t ComputeDecalUnitsRaw(int32_t value, bool isFixed)
{
	return isFixed ? value : static_cast<int64_t>(value) * 65536;
}

}} // namespace zx::acsparity
