// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] What a pool thread reads of a zip lump, through a handle of its own on the archive.

#ifndef ZX_LUMPAHEAD_COMPUTE_H
#define ZX_LUMPAHEAD_COMPUTE_H

namespace zx { namespace lumpahead {

// [Doruk-Aksoy] Whether a zip lump stored with `method` and general-purpose `gpFlags` can be read off the archive's own reader: stored or deflated, and not encrypted.
bool ComputeAheadReadable(int method, int gpFlags);

// [Doruk-Aksoy] The bytes a read of `len` (the whole lump when negative) takes from a lump of `size` bytes.
long ComputeAheadLength(long len, long size);

// [Doruk-Aksoy] Where a zip lump's data starts: past its local header of `headerSize` bytes at `headerPos` and the name and extra field that follow it.
long ComputeZipDataStart(long headerPos, long headerSize, int nameLength, int extraLength);

}} // namespace zx::lumpahead

#endif // ZX_LUMPAHEAD_COMPUTE_H
