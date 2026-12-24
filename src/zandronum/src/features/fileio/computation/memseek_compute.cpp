// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Ported from GZDoom 8aa09768f045 (Braden Obrzut), b14ee50d0d0f (Christoph Oelckers) and 42668c6a5ad5 (alexey.lysiuk): src/files.cpp MemoryReader::Seek.

#include "features/fileio/computation/memseek_compute.h"

#include <cstdio>

namespace zx { namespace fileio {

bool ComputeMemorySeek(long offset, int origin, long pos, long length, long &to)
{
	if (origin == SEEK_CUR) offset += pos;
	else if (origin == SEEK_END) offset += length;
	if (offset < 0 || offset > length) return false;
	to = offset;
	return true;
}

}} // namespace zx::fileio
