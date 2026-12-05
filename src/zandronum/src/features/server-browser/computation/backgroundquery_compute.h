// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Whether a launch asks the server registries in the background a few seconds in (browser.cpp BROWSER_BackgroundTick).

#ifndef ZX_BACKGROUNDQUERY_COMPUTE_H
#define ZX_BACKGROUNDQUERY_COMPUTE_H

#include <cstdint>

namespace zx {

// [Doruk-Aksoy] A single player online asks, unless its game socket is bound to a loopback address (boundInAddr in network byte order), which reaches no registry.
bool ComputeBackgroundRegistryQuery(bool singlePlayer, bool offline, uint32_t boundInAddr);

} // namespace zx

#endif // ZX_BACKGROUNDQUERY_COMPUTE_H
