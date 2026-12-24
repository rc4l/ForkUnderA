// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/gamecopy/computation/linereshape_compute.h"

namespace zx { namespace gamecopy {

bool ComputeLineReshapesWalls(const LineWallLook &was, const LineWallLook &now)
{
	return was.alpha != now.alpha || was.special != now.special || was.drawFlags != now.drawFlags;
}

}} // namespace zx::gamecopy
