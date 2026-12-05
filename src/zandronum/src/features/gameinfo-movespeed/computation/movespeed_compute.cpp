// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "movespeed_compute.h"

namespace zx { namespace movespeed {

int ComputeTierMove(float normMove, float turboPercent)
{
	return (int)(normMove * (turboPercent * 0.01));
}

int ComputeTurboThreshold(float normForwardRun, float normSideRun)
{
	const float fastest = normForwardRun > normSideRun ? normForwardRun : normSideRun;
	const int threshold = (int)(fastest * 256);
	return threshold > kTurboThreshold ? threshold : kTurboThreshold;
}

}} // namespace zx::movespeed
