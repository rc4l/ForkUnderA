// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Many lumps read and unpacked at once on the job pool, each pool thread through its own handle on each archive.

#ifndef ZX_LUMPAHEAD_H
#define ZX_LUMPAHEAD_H

#include <cstddef>
#include <vector>

namespace zx { namespace lumpahead {

// [Doruk-Aksoy] One lump's bytes as ReadLumpsAhead left them; read is false where the pool could not read it, which its caller then reads as before.
struct LumpBytes
{
	bool read = false;
	std::vector<unsigned char> bytes;
};

// [Doruk-Aksoy] The first `len` bytes (the whole lump when negative) of each of `count` lumps read into out[i] on the calling thread's pool; a lump of -1 is skipped.
void ReadLumpsAhead(const int *lumps, size_t count, long len, std::vector<LumpBytes> &out);

}} // namespace zx::lumpahead

#endif // ZX_LUMPAHEAD_H
