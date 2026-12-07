// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_EXACTVALUE_COMPUTE_H
#define ZX_EXACTVALUE_COMPUTE_H

#include <cstdint>

namespace zx { namespace decorateuzdoom {

// [Doruk-Aksoy] The value DECORATE last wrote to one field, and the engine value that write left, which a later engine write changes.
struct ExactValue
{
	int64_t bits;
	double value;
	bool set;
};

// [Doruk-Aksoy] The decimal of fewest digits less than one step from value, a step being the engine's unit, so 10 stored as 9.99999998 reads 10.
double ComputeShortestDecimal(double value, double step);

// [Doruk-Aksoy] Whether the engine holds what was written, within a step and, for an angle, a whole turn apart, rather than a clamp of it.
bool ComputeExactKept(double written, double held, double step, bool angle);

// [Doruk-Aksoy] What a read gives: the value written while the engine still holds what that write left, else the engine's own.
double ComputeExactRead(const ExactValue &exact, int64_t bits, double engineValue);

}} // namespace zx::decorateuzdoom

#endif // ZX_EXACTVALUE_COMPUTE_H
