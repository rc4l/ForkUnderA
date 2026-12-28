// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] How large a range of the level mesh is made for a surface whose shape keeps changing.

#ifndef ZX_MESHROOM_COMPUTE_H
#define ZX_MESHROOM_COMPUTE_H

namespace zx { namespace levelmesh {

// [Doruk-Aksoy] The vertices such a range takes for count of them where it has had already: what it has while they fit, else the next of a few sizes with two triangles to spare, so a range given back suits the next asked for.
inline int ComputeRoomyCount(int count, int had)
{
	const int step = 12, spare = 6;
	return had >= count ? had : (count + spare + step - 1) / step * step;
}

}} // namespace zx::levelmesh

#endif
