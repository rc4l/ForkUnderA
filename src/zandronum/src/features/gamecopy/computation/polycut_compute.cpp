// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/gamecopy/computation/polycut_compute.h"

namespace zx { namespace gamecopy {

bool ComputeMaySplit(unsigned depth, unsigned planes)
{
	const unsigned deepest = 2048;
	return depth < deepest && depth / 2 < planes + 16;
}

} }
