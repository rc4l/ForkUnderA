// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 rc4l

// [rc4l] Whether a .wad under a name of its own may be a whole game.
#ifndef ZX_GAMEFILE_COMPUTE_H
#define ZX_GAMEFILE_COMPUTE_H

#include <cstddef>
#include <string>

namespace zx
{

// [rc4l] Where the lump list of a .wad marked as a game starts and how many bytes it has, from the file's first 12; false for a mod's.
const size_t kWadHeadBytes = 12;
bool ComputeIwadDirectory(const std::string &head, long long &offset, size_t &bytes);

// [rc4l] Whether that list has a palette, without which the .wad is only the base of a mod that brings one.
bool ComputeHasPalette(const std::string &directory);

} // namespace zx

#endif // ZX_GAMEFILE_COMPUTE_H
