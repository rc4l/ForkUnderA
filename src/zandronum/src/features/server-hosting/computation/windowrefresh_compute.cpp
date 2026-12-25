// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "windowrefresh_compute.h"

namespace zx { namespace hosting {

bool ComputeWindowRefreshDue(bool asked, uint32_t nowMs, uint32_t lastMs)
{
	return asked && nowMs - lastMs >= kWindowRefreshMs;
}

}} // namespace zx::hosting
