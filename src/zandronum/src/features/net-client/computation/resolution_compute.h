// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] When a client tells its server the screen's size, which ACS on the server can read.

#ifndef ZX_NETCLIENT_RESOLUTION_COMPUTE_H
#define ZX_NETCLIENT_RESOLUTION_COMPUTE_H

namespace zx { namespace netclient {

// [rc4l] The size the server was last told, and the size on screen with the tics it has held.
struct ResolutionReport
{
	int sentWidth = 0, sentHeight = 0;
	int seenWidth = 0, seenHeight = 0;
	int heldTics = 0;
};

void ComputeNoteResolutionSent(ResolutionReport &report, int width, int height);

// [rc4l] Asked once a tic: whether a size the server does not know has held for `settleTics`, since a dragged window changes size every frame and the server bans a client that sends 100 small commands in ten seconds.
bool ComputeResolutionSettled(ResolutionReport &report, int width, int height, int settleTics);

}} // namespace zx::netclient

#endif // ZX_NETCLIENT_RESOLUTION_COMPUTE_H
