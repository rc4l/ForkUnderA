// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Which of the lumps that define maps a server compares with a joining client's.

#ifndef ZX_MAPINFOAUTH_COMPUTE_H
#define ZX_MAPINFOAUTH_COMPUTE_H

namespace zx { namespace mapinfoauth {

// [Doruk-Aksoy] Whether a lump a MAPINFO includes is compared: any but the core pk3's (file 0), which differ by IWAD between players who may join each other.
bool ComputeIncludeCompared(int file);

// [Doruk-Aksoy] Whether a UMAPINFO is compared: any but the IWAD's own, since re-released IWADs carry one and the originals none.
bool ComputeUMapInfoCompared(int file, int iwadFile);

}} // namespace zx::mapinfoauth

#endif // ZX_MAPINFOAUTH_COMPUTE_H
