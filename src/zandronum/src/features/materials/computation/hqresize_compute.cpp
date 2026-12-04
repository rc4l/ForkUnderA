// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/materials/computation/hqresize_compute.h"

namespace zx { namespace materials {

bool ComputeHqResizeModeBuilt(double mode, bool msvcBuild)
{
	return msvcBuild || mode < kHqResizeAsmFirst;
}

int ComputeHqResizeScaler(int setting, bool hasAlpha, bool msvcBuild)
{
	if (setting < 1 || setting > 9) return 0;
	if (setting >= kHqResizeAsmFirst && (hasAlpha || !msvcBuild)) return setting - 3;
	return setting;
}

}} // namespace zx::materials
