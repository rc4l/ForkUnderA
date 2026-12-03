// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/net-transport/computation/ownsocket_compute.h"

#include <cstring>

namespace zx { namespace nettransport {

bool ComputeIsLoopback(const SocketAddress &address)
{
	if (!address.isIPv6)
		return address.ip4[0] == 127;

	static const unsigned char kLoopback6[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1 };
	static const unsigned char kMappedPrefix[12] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xff, 0xff };
	if (std::memcmp(address.ip6, kLoopback6, sizeof kLoopback6) == 0)
		return true;
	return std::memcmp(address.ip6, kMappedPrefix, sizeof kMappedPrefix) == 0 && address.ip6[12] == 127;
}

bool ComputeFromOwnSocket(const SocketAddress &from, const SocketAddress &local)
{
	if (local.port == 0 || from.port != local.port)
		return false;
	if (ComputeIsLoopback(from))
		return true;
	if (from.isIPv6 != local.isIPv6)
		return false;
	return from.isIPv6 ? std::memcmp(from.ip6, local.ip6, sizeof from.ip6) == 0 : std::memcmp(from.ip4, local.ip4, sizeof from.ip4) == 0;
}

} }
