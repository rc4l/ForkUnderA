// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
#include "features/interpolation/computation/retire_compute.h"

namespace zx { namespace interpolation {

bool ComputeRetiresAtTic(int refcount, bool movedLastTic)
{
	return refcount <= 0 && !movedLastTic;
}

bool ComputeRetiresOnRelease(int refcount, bool server, bool force)
{
	return refcount <= 0 && (server || force);
}

}} // namespace zx::interpolation
