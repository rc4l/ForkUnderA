// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The logical CPUs a thread may run on, from a dev cvar's hex mask, for splitting what a thread shares with the threads beside it.

#ifndef ZX_CPUMASK_COMPUTE_H
#define ZX_CPUMASK_COMPUTE_H

#include <cstdint>

namespace zx { namespace jobs {

// [Doruk-Aksoy] A hex mask, with or without 0x, as its bits; 0, which leaves a thread where the system puts it, for an empty, malformed or overlong one.
inline uint64_t ComputeCpuMask(const char *hex)
{
	if (hex == nullptr)
		return 0;
	if ((hex[0] == '0') && ((hex[1] == 'x') || (hex[1] == 'X')))
		hex += 2;
	uint64_t mask = 0;
	int digits = 0;
	for (; *hex != '\0'; ++hex, ++digits)
	{
		const char c = *hex;
		int v;
		if ((c >= '0') && (c <= '9')) v = c - '0';
		else if ((c >= 'a') && (c <= 'f')) v = c - 'a' + 10;
		else if ((c >= 'A') && (c <= 'F')) v = c - 'A' + 10;
		else return 0;
		if (digits >= 16)
			return 0;
		mask = (mask << 4) | (uint64_t)v;
	}
	return mask;
}

}} // namespace zx::jobs

#endif // ZX_CPUMASK_COMPUTE_H
