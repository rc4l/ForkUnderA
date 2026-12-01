// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
// [rc4l] The text before a level's name on the automap and HUD, as UZDoom's FormatMapName writes it.
#ifndef ZX_MAPLABEL_COMPUTE_H
#define ZX_MAPLABEL_COMPUTE_H

#include <string>

namespace zx { namespace umapinfo {

// [rc4l] The map's label ("*" for none) wins over am_showmaplabel's lump name (1 always, 2 outside hubs), each followed by ": ".
std::string ComputeMapNamePrefix(const std::string &label, const std::string &mapName, int showMapLabel, bool isHub);

}} // namespace zx::umapinfo

#endif // ZX_MAPLABEL_COMPUTE_H
