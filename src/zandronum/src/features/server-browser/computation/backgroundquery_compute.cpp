// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/server-browser/computation/backgroundquery_compute.h"

#include <cstring>

namespace zx {

bool ComputeBackgroundRegistryQuery(bool singlePlayer, bool offline, uint32_t boundInAddr)
{
	// [Doruk-Aksoy] The first octet is the first byte in network order, so the test holds on any byte order.
	unsigned char first;
	std::memcpy(&first, &boundInAddr, 1);
	return singlePlayer && !offline && first != 127;
}

} // namespace zx
