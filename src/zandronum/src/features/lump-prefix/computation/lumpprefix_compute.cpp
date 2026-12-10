// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/lump-prefix/computation/lumpprefix_compute.h"

namespace zx { namespace lumpprefix {

long ComputePrefixSeek(long length, long pos, long offset, int origin)
{
	if (origin == 1) offset += pos;
	else if (origin == 2) offset += length;
	if (offset < 0) return 0;
	return offset > length ? length : offset;
}

long ComputePrefixReadCount(long length, long pos, long len)
{
	return pos + len > length ? length - pos : len;
}

bool ComputePrefixNeedsWhole(long have, long pos, long count)
{
	return pos + count > have;
}

}} // namespace zx::lumpprefix
