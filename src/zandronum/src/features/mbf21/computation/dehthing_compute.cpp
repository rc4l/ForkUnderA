// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/mbf21/computation/dehthing_compute.h"

#include <climits>
#include <cstdlib>

namespace zx { namespace mbf21 {

bool ComputeDehNumber(const char *text, int64_t &value, char **end)
{
	value = (int64_t)strtoll(text, end, 10);
	return value >= INT_MIN && value <= (int64_t)UINT_MAX;
}

unsigned ComputeDehBloodColor(long value)
{
	static const unsigned kColors[] = {
		0,			// 0 - red, Doom's own
		0xffcccccc,	// 1 - grey
		0xff63af57,	// 2 - green
		0xff6357af,	// 3 - blue
		0xffffd300,	// 4 - yellow
		0xff333333,	// 5 - black
		0xffff30ff,	// 6 - purple
		0xffffffff,	// 7 - white
		0xffff8000,	// 8 - orange
	};
	return (value < 0 || value > 8) ? 0u : kColors[value];
}

int ComputeHealthBonusMax(int maxAmount, int dehMaxHealth, bool dehHealthCompat)
{
	if (maxAmount >= 0)
		return maxAmount;
	return dehHealthCompat ? dehMaxHealth : dehMaxHealth * 2;
}

bool ComputeAutomapDrawsKey(bool isKey, bool isDehackedPickup, bool replaceeIsKey)
{
	return isDehackedPickup ? replaceeIsKey : isKey;
}

}} // namespace zx::mbf21
