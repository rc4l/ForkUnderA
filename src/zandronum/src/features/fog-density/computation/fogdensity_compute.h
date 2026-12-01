// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] UZDoom's sector fog density: the halved density a sector keeps, from ACS SetFogDensity's argument or UDMF's fogdensity key.

#ifndef ZX_FOGDENSITY_COMPUTE_H
#define ZX_FOGDENSITY_COMPUTE_H

namespace zx { namespace fogdensity {

// [Doruk-Aksoy] ACS SetFogDensity's argument halved, then held to 0..255, as UZDoom's ACSF_SetFogDensity.
int ComputeAcsFogDensity(int arg);

// [Doruk-Aksoy] UDMF's fogdensity held to 0..512, then halved, as UZDoom's map loader, so a map may reach 256 where a script stops at 255.
int ComputeUdmfFogDensity(int value);

}} // namespace zx::fogdensity

#endif
