// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Which HQ resize modes a build can draw, so the menu offers only those.

#ifndef ZX_HQRESIZE_COMPUTE_H
#define ZX_HQRESIZE_COMPUTE_H

namespace zx { namespace materials {

// [Doruk-Aksoy] The first of the HQnX assembler modes (7-9), which hqresize.cpp builds only with MSVC.
const double kHqResizeAsmFirst = 7.0;

// [Doruk-Aksoy] Whether a build draws an HQ resize mode: every mode with MSVC, none of the assembler ones without.
bool ComputeHqResizeModeBuilt(double mode, bool msvcBuild);

// [Doruk-Aksoy] uzdoom@28516c2def hqresize.cpp: the scaler a setting runs, hqNx (4-6) always the C one and the assembler (7-9) the C one for a texture with alpha or a build without it; 0 for none.
int ComputeHqResizeScaler(int setting, bool hasAlpha, bool msvcBuild);

}} // namespace zx::materials

#endif // ZX_HQRESIZE_COMPUTE_H
