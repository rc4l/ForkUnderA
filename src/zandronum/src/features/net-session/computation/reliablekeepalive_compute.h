// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] When a server sends a client a reliable keepalive, since a client sees a lost reliable packet only when a later one arrives and a quiet map sends none.

#ifndef ZX_RELIABLEKEEPALIVE_COMPUTE_H
#define ZX_RELIABLEKEEPALIVE_COMPUTE_H

namespace zx { namespace net {

// [Doruk-Aksoy] A client's newest reliable sequence as the server last read it (-1 before the first read), and the tic it last changed or a keepalive went.
struct ReliableWatch
{
	int sequence = -1;
	int sinceTic = 0;
};

// [Doruk-Aksoy] Whether a client whose newest reliable sequence reads `sequence` at `gametic` is owed a keepalive, having had no reliable packet for `quietTics`; `watch` is updated as it reads, a keepalive owed counting as one sent.
bool ComputeReliableKeepalive(ReliableWatch &watch, int sequence, int gametic, int quietTics);

}} // namespace zx::net

#endif // ZX_RELIABLEKEEPALIVE_COMPUTE_H
