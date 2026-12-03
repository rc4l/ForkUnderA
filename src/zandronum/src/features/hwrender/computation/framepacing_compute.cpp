// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/hwrender/computation/framepacing_compute.h"

namespace zx { namespace hwrender {

unsigned long long ComputeFenceWaitValue(unsigned long long signalled, int maxAhead)
{
	if (maxAhead <= 0 || signalled <= (unsigned long long)maxAhead) return 0;
	return signalled - (unsigned long long)maxAhead;
}

int ComputePresentInterval(bool vsync, bool pagePaced)
{
	return vsync || pagePaced ? 1 : 0;
}

int ComputeSwapchainImages(bool vsync, bool pagePaced, int forced)
{
	if (pagePaced) return 3;
	if (forced > 0) return forced;
	return vsync ? 2 : 3;
}

bool ComputeSwapchainFollowsSurface(int haveW, int haveH, int wantW, int wantH)
{
	if (wantW <= 0 || wantH <= 0) return false;
	return haveW != wantW || haveH != wantH;
}

}} // namespace zx::hwrender
