// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/frame/computation/overlaypicture_compute.h"

namespace zx { namespace frame {

bool ComputeOverlayKeepsPicture(bool offscreen, bool painted, int quads2D)
{
	return offscreen && painted && quads2D <= 0;
}

}} // namespace zx::frame
