// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The engine's fixed point against the model's map units in doubles, which hold every fixed_t of a map exactly.

#ifndef ZX_LEVELUNITS_H
#define ZX_LEVELUNITS_H

#include <cmath>
#include <cstdint>

#include "r_defs.h"
#include "features/level-geometry/computation/geometry_compute.h"

namespace zx { namespace leveledit {

inline double Units(fixed_t v)
{
	return double(zx::raw(v)) / 65536;
}

inline double Units(int32_t acs)
{
	return double(acs) / 65536;
}

inline fixed_t Fixed(double units)
{
	return fixed_t::FromRaw(int64_t(std::floor(units * 65536 + 0.5)));
}

inline levelgeometry::Point PointOf(const vertex_t &v)
{
	return levelgeometry::Point{ Units(v.x), Units(v.y) };
}

}} // namespace zx::leveledit

#endif
