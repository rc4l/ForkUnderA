// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_FIELDREADS_COMPUTE_H
#define ZX_FIELDREADS_COMPUTE_H

#include <cstdint>

namespace zx { namespace decorateuzdoom {

// [Doruk-Aksoy] The flag a b<FLAG> field names, as UZDoom's ZScript names its flag fields, or nullptr when name is no such field.
const char *ComputeFlagFieldName(const char *name);

// [Doruk-Aksoy] A BloodColor as UZDoom reads it, alpha 255 once set, from ours that keeps the blood translation in the alpha byte.
std::uint32_t ComputeBloodColorRead(std::uint32_t stored);

}} // namespace zx::decorateuzdoom

#endif // ZX_FIELDREADS_COMPUTE_H
