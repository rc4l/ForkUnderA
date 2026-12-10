// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The text of the compiler's symbol dump, which the functionality tracker reads UZDoom's ZScript surface from.
#pragma once
#include <string>
#include <vector>

namespace zs {

// [rc4l] Ten hex digits standing for a declaration's printed syntax tree, blind to letter case and to how whitespace runs.
std::string ComputeSymbolHash(const std::string &printed);

// [rc4l] A version as a script writes it: major.minor, with the revision only when it is not zero, or nothing for 0.0.0.
std::string ComputeVersionText(int major, int minor, int revision);

// [rc4l] One dump line: the cells joined by tabs, with any tab or line break inside a cell turned into a space.
std::string ComputeTsvLine(const std::vector<std::string> &cells);

} // namespace zs
