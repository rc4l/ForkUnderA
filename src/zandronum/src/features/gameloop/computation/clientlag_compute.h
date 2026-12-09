// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The lag notice a client's HUD carries, chosen at the handoff, since the message it makes joins the collector's list a tic in flight also touches.

#ifndef ZX_CLIENTLAG_COMPUTE_H
#define ZX_CLIENTLAG_COMPUTE_H

namespace zx { namespace gameloop {

// [Doruk-Aksoy] The notice for a client whose server or own link lags, the server's first, or NULL when neither does or this is no client.
inline const char *ComputeClientLagMessage(bool client, bool serverLagging, bool clientLagging)
{
	if (!client) return nullptr;
	if (serverLagging) return "Waiting for server...";
	if (clientLagging) return "CONNECTION INTERRUPTED!";
	return nullptr;
}

}} // namespace zx::gameloop

#endif // ZX_CLIENTLAG_COMPUTE_H
