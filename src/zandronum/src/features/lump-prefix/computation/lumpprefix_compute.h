// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Where a read of a lump unpacked only at its start lands, as FWadLump reads a cached lump.

#ifndef ZX_LUMPPREFIX_COMPUTE_H
#define ZX_LUMPPREFIX_COMPUTE_H

namespace zx { namespace lumpprefix {

// [Doruk-Aksoy] The position a seek from `pos` by `offset` from SEEK_SET, SEEK_CUR or SEEK_END (0, 1, 2) reaches in a lump of `length` bytes, held inside it as FWadLump::Seek holds a cached lump's.
long ComputePrefixSeek(long length, long pos, long offset, int origin);

// [Doruk-Aksoy] How many of `len` bytes a read at `pos` returns from a lump of `length` bytes, none past its end.
long ComputePrefixReadCount(long length, long pos, long len);

// [Doruk-Aksoy] Whether `count` bytes read at `pos` reach past the `have` bytes unpacked so far, so the whole lump must be unpacked first.
bool ComputePrefixNeedsWhole(long have, long pos, long count);

}} // namespace zx::lumpprefix

#endif // ZX_LUMPPREFIX_COMPUTE_H
