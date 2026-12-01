// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/mbf21/computation/dehthing_compute.h"

namespace zx { namespace mbf21 {

unsigned ComputeDehBloodColor(long value)
{
	static const unsigned kColors[] = {
		0,			// 0 - red, Doom's own
		0xffcccccc,	// 1 - grey
		0xff63af57,	// 2 - green
		0xff6357af,	// 3 - blue
		0xffffd300,	// 4 - yellow
		0xff333333,	// 5 - black
		0xffff30ff,	// 6 - purple
		0xffffffff,	// 7 - white
		0xffff8000,	// 8 - orange
	};
	return (value < 0 || value > 8) ? 0u : kColors[value];
}

}} // namespace zx::mbf21
