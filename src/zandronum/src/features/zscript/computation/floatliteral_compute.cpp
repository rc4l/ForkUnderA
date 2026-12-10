// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/zscript/computation/floatliteral_compute.h"

#include <cstdio>

namespace zs {

std::string ComputeFloatLiteral(double value, bool single)
{
	const int length = std::snprintf(nullptr, 0, "%.4f", value);
	std::string out(size_t(length), '\0');
	std::snprintf(&out[0], out.size() + 1, "%.4f", value);
	if (single) out += 'f';
	return out;
}

} // namespace zs
