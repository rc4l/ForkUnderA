// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
// [rc4l] UMAPINFO lumps read into the level infos, as UZDoom's gamedata/umapinfo.cpp does it.
#ifndef ZX_UMAPINFO_H
#define ZX_UMAPINFO_H

struct level_info_t;

namespace zx { namespace umapinfo {

// [rc4l] Reads a UMAPINFO lump: its episode lines take effect now, its map blocks wait for CommitUMapInfo.
void ParseUMapInfo(int lump);

// [rc4l] Applies the waiting map blocks over the level infos, new maps starting from the given defaults.
void CommitUMapInfo(level_info_t *defaultinfo);

}} // namespace zx::umapinfo

#endif // ZX_UMAPINFO_H
