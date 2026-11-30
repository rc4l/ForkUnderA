// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/models/computation/modelnormal_compute.h"

namespace zx { namespace models {

// [Doruk-Aksoy] One component as SetNormal packs it.
static unsigned PackComponent(float n)
{
	int i = int(n * 512);
	i = i < -512 ? -512 : (i > 511 ? 511 : i);
	return (unsigned)i & 1023u;
}

unsigned ComputePackNormal(float nx, float ny, float nz)
{
	return (PackComponent(nz) << 20) | (PackComponent(ny) << 10) | PackComponent(nx);
}

void ComputeUnpackNormal(unsigned packed, float out[3])
{
	for (int c = 0; c < 3; c++)
	{
		const unsigned bits = (packed >> (10 * c)) & 1023u;
		const int v = bits >= 512u ? int(bits) - 1024 : int(bits);
		const float f = float(v) / 511.f;
		out[c] = f < -1.f ? -1.f : f;
	}
}

void ComputeMd2Normal(const float in[3], float out[3])
{
	// [Doruk-Aksoy] models.h's axis order VX, VZ, VY: the file's x, y and z land at 0, 2 and 1, as LoadGeometry places a position.
	out[0] = in[0];
	out[2] = in[1];
	out[1] = in[2];
}

}} // namespace zx::models
