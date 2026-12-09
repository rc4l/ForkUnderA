// [Doruk-Aksoy] Whether a save's map still comes from the wad it was saved from, since a save loaded onto another wad's map of the same name reads its world into sectors that map does not have.
// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
#ifndef ZX_SAVEMAPWAD_COMPUTE_H
#define ZX_SAVEMAPWAD_COMPUTE_H

// [Doruk-Aksoy] True when the wad a save names for its map and the wad supplying that map now are the same name, case aside; NULL for either means the IWAD or the engine's own files, as a save names no wad then.
bool ComputeSaveMapWadMatches(const char *savedMapWad, const char *mapWadNow);

#endif // ZX_SAVEMAPWAD_COMPUTE_H
