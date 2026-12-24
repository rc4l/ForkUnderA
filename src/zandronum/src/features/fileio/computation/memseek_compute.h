// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Where a seek in a reader over memory lands, as GZDoom's MemoryReader::Seek has it since 2018.

#ifndef ZX_FILEIO_MEMSEEK_COMPUTE_H
#define ZX_FILEIO_MEMSEEK_COMPUTE_H

namespace zx { namespace fileio {

// [Doruk-Aksoy] The position a seek by offset from origin (SEEK_SET, SEEK_CUR, SEEK_END) reaches in length bytes read up to pos, end included; false, moving nothing, for one outside them.
bool ComputeMemorySeek(long offset, int origin, long pos, long length, long &to);

}} // namespace zx::fileio

#endif // ZX_FILEIO_MEMSEEK_COMPUTE_H
