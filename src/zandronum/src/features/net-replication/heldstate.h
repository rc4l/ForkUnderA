// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Each player's held amounts as clients were last told, compared at the tic's end while a mod's scripts are loaded (computation/heldstate_compute).

#ifndef ZX_HELDSTATE_H
#define ZX_HELDSTATE_H

#include <vector>

struct player_t;
struct PClass;

namespace zx { namespace netreplication {

struct HeldAmount;

// [rc4l] From features/zscript as a mod's scripts load or unload: whether a server compares held amounts each tic.
void TrackHeldAmounts(bool on);

// [rc4l] A command that set a player's amount of a type on every client, so the compare does not send it again.
void NoteSentHeld(int player, const PClass *type, int amount, unsigned flags);

// [rc4l] From SendChanges: each held amount that differs from what clients were told, to every client.
void SendHeldAmounts();

// [rc4l] Around a player's weapon states on a server, whose changes to held amounts the player's own client makes too.
class PredictedHeldScope
{
public:
	explicit PredictedHeldScope(player_t *player);
	~PredictedHeldScope();

private:
	int Player;
	std::vector<HeldAmount> *Before;
};

}} // namespace zx::netreplication

#endif // ZX_HELDSTATE_H
