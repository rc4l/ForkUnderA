// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

// [MGOOOOOO] Whether a stop of a player's sound channel the server tells is one this client's own copy of the player already ran.
#ifndef ZX_OWNSTOP_COMPUTE_H
#define ZX_OWNSTOP_COMPUTE_H

namespace zx { namespace netclient {

// [MGOOOOOO] Two seconds of tics, a longer round trip than any game is playable at.
const int kOwnStopTics = 70;

// [MGOOOOOO] The stops this client ran on one channel that the server's word of is still to come, and the tic of the last.
struct OwnStops
{
	int tic = 0;
	int owed = 0;
};

// [MGOOOOOO] One more run here now.
void ComputeNoteOwnStop(OwnStops &stops, int now);

// [MGOOOOOO] Whether a stop told now is the word of one run here, which it uses up, so sounds begun here since are newer than it.
bool ComputeTakeOwnStop(OwnStops &stops, int now);

}} // namespace zx::netclient

#endif // ZX_OWNSTOP_COMPUTE_H
