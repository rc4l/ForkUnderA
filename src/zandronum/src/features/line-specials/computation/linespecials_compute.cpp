// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/line-specials/computation/linespecials_compute.h"

namespace zx { namespace linespecials {

bool ComputeSpecialKnown(int num)
{
	return num >= 0 && num < kLineSpecialCount;
}

bool ComputeSpecialFitsByte(int num)
{
	return num >= 0 && num <= 255;
}

}} // namespace zx::linespecials
