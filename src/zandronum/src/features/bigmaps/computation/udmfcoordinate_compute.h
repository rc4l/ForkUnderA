// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Whether a UDMF coordinate fits the 16.16 fixed point the loader reads it into.

#ifndef ZX_UDMFCOORDINATE_COMPUTE_H
#define ZX_UDMFCOORDINATE_COMPUTE_H

namespace zx { namespace bigmaps {

// [Doruk-Aksoy] False past -32768 or 32767.99998 units (and for NaN), where FLOAT2FIXED would wrap the value round to the far side of the map.
bool ComputeUdmfCoordinateFits(double units);

}} // namespace zx::bigmaps

#endif
