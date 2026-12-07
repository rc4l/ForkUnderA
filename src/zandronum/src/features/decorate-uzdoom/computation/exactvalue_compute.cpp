// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-uzdoom/computation/exactvalue_compute.h"

#include <cmath>

namespace zx { namespace decorateuzdoom {

double ComputeShortestDecimal(double value, double step)
{
	// [Doruk-Aksoy] Powers of ten from a table, since pow's last bit may differ between a server's and a client's library.
	static const double scales[] = { 1, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9, 1e10 };
	for (double scale : scales)
	{
		const double candidate = std::round(value * scale) / scale;
		if (std::fabs(candidate - value) < step)
			return candidate;
	}
	return value;
}

bool ComputeExactKept(double written, double held, double step, bool angle)
{
	double apart = written - held;
	if (angle)
		apart -= 360 * std::round(apart / 360);
	return std::fabs(apart) < step;
}

double ComputeExactRead(const ExactValue &exact, int64_t bits, double engineValue)
{
	return exact.set && exact.bits == bits ? exact.value : engineValue;
}

}} // namespace zx::decorateuzdoom
