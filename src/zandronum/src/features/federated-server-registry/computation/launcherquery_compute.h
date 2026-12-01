// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

// [Kaori-Chani] What a launcher query asks a server for, read from its bytes as the server's byte
// stream reads them.

#ifndef ZX_LAUNCHERQUERY_COMPUTE_H
#define ZX_LAUNCHERQUERY_COMPUTE_H

#include <cstddef>

namespace zx
{

// [Kaori-Chani] sv_main.h's SQF_EXTENDED_INFO, static_asserted in sv_main.cpp, which has both.
const unsigned int kLauncherQueryExtendedInfo = 0x80000000u;

// [Kaori-Chani] The optional trailing byte's value that asks for a reply in segments.
const unsigned char kLauncherQuerySegmented = 2;

struct LauncherQuery
{
	unsigned int flags;
	unsigned int time;
	unsigned int flags2;
	bool segmented;
	// [Kaori-Chani] How far the stream moves, past the end too when a long ran out, as
	// BYTESTREAM_s::ReadLong moves it.
	size_t consumed;
};

// [Kaori-Chani] The query in the size bytes after its challenge's first byte, a long that runs
// past them reading as -1.
LauncherQuery ComputeLauncherQuery(const unsigned char *data, size_t size);

} // namespace zx

#endif // ZX_LAUNCHERQUERY_COMPUTE_H
