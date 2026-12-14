// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/lump-ahead/computation/lumpahead_compute.h"

namespace zx { namespace lumpahead {

// [Doruk-Aksoy] The zip method numbers and encryption bit, as file_zip.cpp reads them.
static const int kMethodStored = 0;
static const int kMethodDeflate = 8;
static const int kFlagEncrypted = 1;

bool ComputeAheadReadable(int method, int gpFlags)
{
	return (method == kMethodStored || method == kMethodDeflate) && (gpFlags & kFlagEncrypted) == 0;
}

long ComputeAheadLength(long len, long size)
{
	if (size <= 0) return 0;
	return (len < 0 || len > size) ? size : len;
}

long ComputeZipDataStart(long headerPos, long headerSize, int nameLength, int extraLength)
{
	return headerPos + headerSize + nameLength + extraLength;
}

}} // namespace zx::lumpahead
