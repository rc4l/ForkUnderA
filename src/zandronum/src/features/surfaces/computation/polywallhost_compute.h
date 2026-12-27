// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] Where a polyobject wall finds the sector it stands in, whose planes, light and pegging UZDoom's AddLine draws it with (currentsector), not its line's own front sector, which is the polyobject's control box.

#ifndef ZX_SURFACES_POLYWALLHOST_COMPUTE_H
#define ZX_SURFACES_POLYWALLHOST_COMPUTE_H

namespace zx { namespace surfaces {

// [Doruk-Aksoy] How far behind the wall the probe sits, inside the polyobject's body, so a wall lying on a sector's edge finds the sector the polyobject is in.
const float kPolyWallProbeInset = 1.f;

// [Doruk-Aksoy] The point a polyobject wall drawn from (ax, ay) to (bx, by) in side order looks its sector up at: its middle, moved kPolyWallProbeInset to the wall's back (left of a->b); a wall of no length gives its middle.
void ComputePolyWallProbe(float ax, float ay, float bx, float by, float &px, float &py);

// [Doruk-Aksoy] Whether a side's textures are pegged to its own line's sectors rather than those it stands in: a two-sided polyobject line's.
bool ComputePegsToOwnSectors(bool polyobject, bool twoSided);

}} // namespace zx::surfaces

#endif
