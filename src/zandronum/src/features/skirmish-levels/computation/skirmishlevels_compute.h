// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Whether the skirmish and callvote level list names a map, told from the lumps P_OpenMapData would read rather than by opening it.

#ifndef ZX_SKIRMISHLEVELS_COMPUTE_H
#define ZX_SKIRMISHLEVELS_COMPUTE_H

namespace zx { namespace skirmishlevels {

// [Doruk-Aksoy] Not there, there by its lump alone, or to be opened as P_OpenMapData checks it.
enum class MapPresence { Absent, Present, Open };

// [Doruk-Aksoy] P_OpenMapData's choice among the map's short-name lump and its maps/NAME.wad and .map lumps (-1 where missing): a lump in a WAD, or an external file, is opened, as reading it unpacks nothing, while a pk3's map file is taken as there, as opening it unpacked every embedded wad at launch.
MapPresence ComputeMapPresence(bool externalFile, int lumpName, int lumpWad, int lumpMap);

}} // namespace zx::skirmishlevels

#endif // ZX_SKIRMISHLEVELS_COMPUTE_H
