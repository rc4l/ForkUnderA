// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] The gaps in a level's GL nodes and the flats that fill them, see README.md.

#ifndef ZX_NODEHOLES_H
#define ZX_NODEHOLES_H

#include <vector>
#include "features/nodeholes/computation/nodeholes_compute.h"

namespace zx { namespace nodeholes {

// [Doruk-Aksoy] Links the loaded level's minisegs that are each other's partners and finds its holes, once its render sectors are set.
void FindHoles();
void ForgetHoles();
// [Doruk-Aksoy] Or one subsector's, which features/level-edit changed.
void ForgetHole(int subsector);

// [Doruk-Aksoy] The triangles (three points each, clockwise) a subsector's flats draw past its own edges, or NULL; `solid` false for a translucent plane, which one subsector of each hole's edge draws alone.
const std::vector<HolePoint> *FillFor(int subsector, bool solid);

}} // namespace zx::nodeholes

#endif // ZX_NODEHOLES_H
