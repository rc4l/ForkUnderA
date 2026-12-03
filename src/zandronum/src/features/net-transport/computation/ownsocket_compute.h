// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Whether a datagram a server read left its own game socket, decided from the two addresses alone.

#ifndef ZX_OWNSOCKET_COMPUTE_H
#define ZX_OWNSOCKET_COMPUTE_H

namespace zx { namespace nettransport {

// [Doruk-Aksoy] An address as NETADDRESS_s holds it, the port in either byte order as long as both compared share it.
struct SocketAddress
{
	unsigned char ip4[4] = {};
	unsigned char ip6[16] = {};
	bool isIPv6 = false;
	unsigned short port = 0;
};

// [Doruk-Aksoy] Whether the address is this machine's loopback: 127.0.0.0/8, ::1 or a v4 loopback mapped into v6.
bool ComputeIsLoopback(const SocketAddress &address);

// [Doruk-Aksoy] Whether a datagram from `from` came from the game socket bound at `local`: the same port, from loopback or from the address the socket is known by; never for a socket with no port.
bool ComputeFromOwnSocket(const SocketAddress &from, const SocketAddress &local);

} }

#endif // ZX_OWNSOCKET_COMPUTE_H
