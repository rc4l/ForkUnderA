// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/net-session/computation/floodcheck_compute.h"

#include <cstring>

namespace zx { namespace net {

bool ComputeTimeInstancesFlood(const int (&oldestFirst)[TIME_INSTANCES], int gametic)
{
	// [rc4l] The window for each earlier instance, the oldest's the longest.
	static const int intervalTicks[TIME_INSTANCES] = { 105, 42, 7 };
	for (int i = TIME_INSTANCES - 1; i >= 0; i--)
	{
		if (oldestFirst[i] > 0 && gametic - oldestFirst[i] <= intervalTicks[i])
			return true;
	}
	return false;
}

bool ComputeIsLoopbackAddress(bool v6, const unsigned char (&ip4)[4], const unsigned char (&ip6)[16])
{
	if (!v6) return ip4[0] == 127;
	// [Doruk-Aksoy] ::1, or an IPv4 loopback address mapped into IPv6 (::ffff:127.x.x.x).
	static const unsigned char one[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1 };
	static const unsigned char mapped[12] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xff, 0xff };
	return memcmp(ip6, one, sizeof(one)) == 0 || (memcmp(ip6, mapped, sizeof(mapped)) == 0 && ip6[12] == 127);
}

}} // namespace zx::net
