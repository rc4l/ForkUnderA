// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The time a client's parse reads as now: the datagram's arrival, which a parse set aside beside a tic in flight must not move.

#ifndef ZX_PARSECLOCK_COMPUTE_H
#define ZX_PARSECLOCK_COMPUTE_H

namespace zx { namespace netclient {

// [Doruk-Aksoy] A datagram off the socket reads its arrival, anything else (a demo's packets) reads now.
unsigned int ComputeParseClockMS(bool fromSocket, unsigned int arrivalMS, unsigned int nowMS);

}} // namespace zx::netclient

#endif // ZX_PARSECLOCK_COMPUTE_H
