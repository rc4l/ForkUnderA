// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_METHODNOOPS_COMPUTE_H
#define ZX_METHODNOOPS_COMPUTE_H

#include <cstddef>

namespace zx { namespace decoratemethods {

// [Doruk-Aksoy] UZDoom's declarations of the methods that load and do nothing, giving 0, null or false, until a group's PR ports each; their number in *count.
const char *const *ComputeNoOpMethodDeclarations(size_t *count);

}} // namespace zx::decoratemethods

#endif // ZX_METHODNOOPS_COMPUTE_H
