// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/materials/computation/hqresize_compute.h"

namespace zx { namespace materials {

bool ComputeHqResizeModeBuilt(double mode, bool msvcBuild)
{
	return msvcBuild || mode < kHqResizeAsmFirst;
}

}} // namespace zx::materials
