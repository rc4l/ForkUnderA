// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Which planes of a sector's 3D floors are drawn, uzdoom@a8e7a7c9c9f6cd372a32ff5cf45ca6b55b24a73d HWFlat::ProcessSector's overlap trim: a plane at or past the sector's own, or one a neighbouring slab's covers, is not.

#ifndef ZX_SLABFACES_COMPUTE_H
#define ZX_SLABFACES_COMPUTE_H

namespace zx { namespace levelmesh {

// [Doruk-Aksoy] One 3D floor at its sector's middle, heights in raw 1/65536 units.
struct SlabPlanes
{
	long long top, bottom;
	bool draws;                      // [Doruk-Aksoy] it exists and draws planes, and is no software copy (FF_THISINSIDE)
	bool invert, both;               // [Doruk-Aksoy] FF_INVERTPLANES and FF_BOTHPLANES
	bool fix;                        // [Doruk-Aksoy] FF_FIX, whose bottom draws wherever it is
	bool translucent;
	bool topCopied, bottomCopied;    // [Doruk-Aksoy] a plane a neighbouring slab already draws
};

// [Doruk-Aksoy] Which of a slab's four faces are drawn, named by the plane and the way it faces.
struct SlabFaces
{
	bool topUp = false, topDown = false, bottomUp = false, bottomDown = false;
};

// [Doruk-Aksoy] The faces of n slabs, top down, in a sector between floor and ceiling.
void ComputeSlabFaces(long long floor, long long ceiling, const SlabPlanes *slabs, int n, SlabFaces *out);

} }   // namespace zx::levelmesh

#endif
