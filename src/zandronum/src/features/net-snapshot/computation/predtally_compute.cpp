// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "predtally_compute.h"

namespace zx { namespace netsnapshot {

static long long Magnitude(long long v)
{
	return v < 0 ? -v : v;
}

void ComputePredTallyAdd(PredTally &tally, long long dx, long long dy, long long dz)
{
	const long long unit = 65536;
	const long long xy = Magnitude(dx) + Magnitude(dy);
	const long long z = Magnitude(dz);
	tally.Compared++;
	if (xy >= unit || z >= unit) tally.Missed++;
	if (xy > tally.WorstXY) tally.WorstXY = xy;
	if (z > tally.WorstZ) tally.WorstZ = z;
}

}} // namespace zx::netsnapshot
