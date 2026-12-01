// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "computation/intermissionscreen_compute.h"

namespace zx {

int ComputeIntermissionScreen(int state, int lastDrawn, int leaving)
{
	return state == leaving ? lastDrawn : state;
}

} // namespace zx
