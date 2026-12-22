// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "udmfcoordinate_compute.h"

namespace zx { namespace bigmaps {

bool ComputeUdmfCoordinateFits(double units)
{
	// [Doruk-Aksoy] Written so NaN fails both comparisons and is refused.
	const double scaled = units * 65536.0;
	return scaled >= -2147483648.0 && scaled <= 2147483647.0;
}

}} // namespace zx::bigmaps
