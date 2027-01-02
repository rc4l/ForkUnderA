// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Pairs of joined mouths, such as a wormhole's, told to the flow maps so that walkers on their way to a player go through.
#ifndef ZX_SMARTCHASE_PASSAGES_H
#define ZX_SMARTCHASE_PASSAGES_H

#include <vector>

namespace zx { namespace smartchase {

// [Doruk-Aksoy] Two mouths in map units, each a sphere round a centre: whoever walks into one comes out of the other on the opposite side.
struct Passage
{
	int id;		// the same from tic to tic, never 0
	double x[2], y[2], z[2];
	double radius;
};

// [Doruk-Aksoy] Every pair there is, once a tic after the thinkers where the monsters are run, and none when there are none.
void SetPassages(const std::vector<Passage> &passages);

}} // namespace zx::smartchase

#endif // ZX_SMARTCHASE_PASSAGES_H
