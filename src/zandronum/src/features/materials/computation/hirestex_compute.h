// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Where hirestex.cpp's external replacement names live, so a batch of lookups checks each folder once.

#ifndef ZX_HIRESTEX_COMPUTE_H
#define ZX_HIRESTEX_COMPUTE_H

#include <string>

namespace zx { namespace materials {

// [Doruk-Aksoy] The folder under the program's folder that a "%s<folder>/<name>.%s" pattern names its files in, empty for one with none.
std::string ComputeHiresFolder(const char *pattern);

}} // namespace zx::materials

#endif // ZX_HIRESTEX_COMPUTE_H
