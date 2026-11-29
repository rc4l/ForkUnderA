// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/acs-position/computation/acsposition_compute.h"

namespace zx { namespace acsposition {

OriginPlan ComputeOriginPlan(int flags)
{
	return { (flags & kOriginTestFit) != 0, (flags & kOriginNoInterp) != 0 };
}

int ComputeOriginResult(bool hasActor, bool testFit, bool fits)
{
	return hasActor && (!testFit || fits) ? 1 : 0;
}

}} // namespace zx::acsposition
