// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] A float constant as the parse tree's printer writes it, at whatever length its digits take.
#pragma once

#include <string>

namespace zs {

// [rc4l] The value to four decimals, with an f after it for a single-precision constant.
std::string ComputeFloatLiteral(double value, bool single);

} // namespace zs
