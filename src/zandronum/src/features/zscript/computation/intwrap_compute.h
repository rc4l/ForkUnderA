// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Script int arithmetic, which wraps as two's complement where C++ leaves a signed overflow undefined; inline, since the interpreter runs it per instruction.
#pragma once

#include <cstdint>

namespace zs {

inline int ComputeWrapAdd(int a, int b) { return int(uint32_t(a) + uint32_t(b)); }
inline int ComputeWrapSub(int a, int b) { return int(uint32_t(a) - uint32_t(b)); }
inline int ComputeWrapMul(int a, int b) { return int(uint32_t(a) * uint32_t(b)); }
inline int ComputeWrapNeg(int a) { return int(0u - uint32_t(a)); }

} // namespace zs
