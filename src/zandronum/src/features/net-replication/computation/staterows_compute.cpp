// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/net-replication/computation/staterows_compute.h"

namespace zx { namespace netreplication {

unsigned ComputeLevelChanges(const LevelRow &sent, const LevelRow &now)
{
	unsigned out = 0;
	if (sent.gravity != now.gravity || sent.airControl != now.airControl) out |= LF_Limits;
	if (sent.totalMonsters != now.totalMonsters) out |= LF_TotalMonsters;
	if (sent.killedMonsters != now.killedMonsters) out |= LF_KilledMonsters;
	if (sent.totalItems != now.totalItems) out |= LF_TotalItems;
	if (sent.foundItems != now.foundItems) out |= LF_FoundItems;
	if (sent.totalSecrets != now.totalSecrets) out |= LF_TotalSecrets;
	if (sent.foundSecrets != now.foundSecrets) out |= LF_FoundSecrets;
	return out;
}

unsigned ComputePlayerChanges(const PlayerRow &sent, const PlayerRow &now)
{
	if (!now.inGame) return sent.inGame ? unsigned(PF_Presence) : 0u;
	if (!sent.inGame) return PF_Presence | PF_Sent;
	unsigned out = 0;
	if (sent.health != now.health || sent.bodyHealth != now.bodyHealth) out |= PF_Health;
	if (sent.frags != now.frags) out |= PF_Frags;
	if (sent.kills != now.kills) out |= PF_Kills;
	return out;
}

LevelRow ComputeTakeFamilies(const LevelRow &sent, const LevelRow &now, unsigned families)
{
	LevelRow out = sent;
	if (families & LF_Limits)
	{
		out.gravity = now.gravity;
		out.airControl = now.airControl;
	}
	if (families & LF_TotalMonsters) out.totalMonsters = now.totalMonsters;
	if (families & LF_KilledMonsters) out.killedMonsters = now.killedMonsters;
	if (families & LF_TotalItems) out.totalItems = now.totalItems;
	if (families & LF_FoundItems) out.foundItems = now.foundItems;
	if (families & LF_TotalSecrets) out.totalSecrets = now.totalSecrets;
	if (families & LF_FoundSecrets) out.foundSecrets = now.foundSecrets;
	return out;
}

PlayerRow ComputeTakeFamilies(const PlayerRow &sent, const PlayerRow &now, unsigned families)
{
	PlayerRow out = sent;
	if (families & PF_Health)
	{
		out.health = now.health;
		out.bodyHealth = now.bodyHealth;
	}
	if (families & PF_Frags) out.frags = now.frags;
	if (families & PF_Kills) out.kills = now.kills;
	if (families & PF_Presence) out.inGame = now.inGame;
	return out;
}

}} // namespace zx::netreplication
