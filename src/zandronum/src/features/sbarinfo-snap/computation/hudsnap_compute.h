// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO
//
// [MGOOOOOO] Where an SBARINFO image starts on the screen when its art is finer than the HUD's virtual units.

#ifndef ZX_HUDSNAP_COMPUTE_H
#define ZX_HUDSNAP_COMPUTE_H

namespace zx { namespace sbar {

// [MGOOOOOO] The start along one axis that puts the image's drawn corner (start minus cornerOffset) on the first pixel its exact box already covers (a half rounds down) when artPixels exceed the virtualUnits it covers, so it samples the same art pixels wherever the HUD places it; any other image keeps its exact start.
double ComputeHudSnappedStart(double start, double cornerOffset, double artPixels, double virtualUnits);

// [MGOOOOOO] A clip edge placed before its image's start moved from oldStart to newStart, moved with it so it cuts the same art; an edge that is not set stays put.
double ComputeHudSnappedClip(double edge, bool set, double oldStart, double newStart);

}} // namespace zx::sbar

#endif // ZX_HUDSNAP_COMPUTE_H
