// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] net-client's public header: what a client has applied from its server, for what draws from its world.

#ifndef ZX_NETCLIENT_H
#define ZX_NETCLIENT_H

namespace zx { namespace netclient {

// [rc4l] A server packet applied (CLIENT_ParsePacket), the one thing that changes a client's world between its tics.
// [Doruk-Aksoy] Noted only for a packet with a command that may change the render copy (ComputeCommandChangesCopy), not one of sounds alone.
void NoteCopyPacket();

// [rc4l] How many such packets this process has applied since it started.
unsigned CopyPackets();

// [Doruk-Aksoy] A server packet wrote (or may write) a sector, side or line, which a fill cannot trust a tic's end scan of afterwards.
void NoteMapWrite();

// [Doruk-Aksoy] How many such writes since the process started, safe to read from the game thread's scan.
unsigned MapWrites();

// [Doruk-Aksoy] While one lives, the parse reads a datagram off the socket that arrived at arrivalMS.
class SocketParseScope
{
public:
	explicit SocketParseScope(unsigned arrivalMS);
	~SocketParseScope();
	SocketParseScope(const SocketParseScope &) = delete;
	SocketParseScope &operator=(const SocketParseScope &) = delete;
};

// [Doruk-Aksoy] Now on the parse's clock (ComputeParseClockMS): the arrival of the datagram being parsed, else I_MSTime.
unsigned ParseClockMS();

// [rc4l] The screen size a command just told the server, and whether another has settled since that it must be told, asked once a tic.
void NoteResolutionSent(int width, int height);
bool ResolutionSettled(int width, int height);

}} // namespace zx::netclient

#endif // ZX_NETCLIENT_H
