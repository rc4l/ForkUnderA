// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

#include "features/federated-server-registry/computation/launcherquery_compute.h"

namespace zx
{

namespace
{

// [Kaori-Chani] One little-endian long at offset, or -1 when it does not fit, as
// BYTESTREAM_s::ReadLong reads one.
unsigned int ReadLongAt(const unsigned char *data, size_t size, size_t offset)
{
	if (offset + 4 > size)
		return 0xFFFFFFFFu;
	return data[offset] | (data[offset + 1] << 8) | (data[offset + 2] << 16)
		| (static_cast<unsigned int>(data[offset + 3]) << 24);
}

} // namespace

LauncherQuery ComputeLauncherQuery(const unsigned char *data, size_t size)
{
	LauncherQuery query = {};
	// [Kaori-Chani] The challenge long's other three bytes come first.
	size_t at = 3;
	query.flags = ReadLongAt(data, size, at);
	at += 4;
	query.time = ReadLongAt(data, size, at);
	at += 4;
	if (query.flags & kLauncherQueryExtendedInfo)
	{
		query.flags2 = ReadLongAt(data, size, at);
		at += 4;
	}
	if (at + 1 <= size)
	{
		query.segmented = data[at] == kLauncherQuerySegmented;
		at += 1;
	}
	query.consumed = at;
	return query;
}

} // namespace zx
