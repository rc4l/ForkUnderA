// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The X11R6RGB lump's colour names, read once into an index where each lookup used to parse the lump again.

#ifndef ZX_COLORNAMES_COMPUTE_H
#define ZX_COLORNAMES_COMPUTE_H

#include <string>
#include <unordered_map>

namespace zx {

// [Doruk-Aksoy] Each lower-case name and its colour as "#rrggbb".
typedef std::unordered_map<std::string, std::string> ColorNames;

// [Doruk-Aksoy] The names of a table of "red green blue name" lines, the first of two alike kept; false when it breaks off into something else, with the names before that kept.
bool ComputeColorNames(const std::string &text, ColorNames &out);

// [Doruk-Aksoy] The colour a name stands for in any case, or "" for a name the table lacks.
std::string ComputeColorByName(const ColorNames &names, const char *name);

} // namespace zx

#endif // ZX_COLORNAMES_COMPUTE_H
