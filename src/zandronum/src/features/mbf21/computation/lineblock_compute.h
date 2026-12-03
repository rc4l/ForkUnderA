// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] UZDoom's P_IsBlockedByLine (uzdoom@c4ed0cefd): one rule for whether a line blocks an actor, which moving, sliding and a polyobject's push all ask.

#ifndef ZX_LINEBLOCK_COMPUTE_H
#define ZX_LINEBLOCK_COMPUTE_H

namespace zx { namespace mbf21 {

// [Doruk-Aksoy] The line's blocking flags and what the actor is to them.
struct LineBlockInput
{
	bool lineBlocksAll;			// ML_BLOCKING or ML_BLOCKEVERYTHING
	bool lineBlocksMonsters;	// ML_BLOCKMONSTERS
	bool lineBlocksLandMonsters;	// MBF21's ML_BLOCKLANDMONSTERS
	bool lineBlocksPlayers;		// ML_BLOCK_PLAYERS
	bool lineBlocksFloaters;	// ML_BLOCK_FLOATERS
	bool passesMonsterLines;	// MF3_NOBLOCKMONST, or a friend under COMPATF_NOBLOCKFRIENDS
	bool floats;				// MF_FLOAT
	bool blockedAsPlayer;		// a player, or MF8_BLOCKASPLAYER
};

// [Doruk-Aksoy] Whether the line blocks the actor: always for a blocking line, monster lines unless it passes them (land-monster lines unless it floats), player lines for a player or one blocked as one, floater lines for a floater.
bool ComputeLineBlocks(const LineBlockInput &in);

}} // namespace zx::mbf21

#endif
