// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MobiusU9B

#include "features/net-replication/playerstate.h"
#include "features/net-session/netrole.h"

#include "sv_commands.h"
#include "g_shared/a_pickups.h"

#include <set>

namespace zx { namespace netreplication {

void SendUserCVar(int playernum, FName name)
{
	std::set<FName> names;
	names.insert(name);
	SERVERCOMMANDS_SetPlayerUserInfo(playernum, names);
}

void SendSelectedInventory(int playernum, const AInventory *item, bool showInventoryBar)
{
	if (zx::net::IsServer())
		SERVERCOMMANDS_PlayerSetSelectedInventory(playernum, item, showInventoryBar);
}

void SendPlayerSoundClass(int playernum)
{
	if (zx::net::IsServer())
		SERVERCOMMANDS_SetPlayerSoundClass(playernum);
}

void SendWeaponAmmo(int playernum, AWeapon *weapon)
{
	if (!zx::net::IsServer() || weapon == NULL)
		return;
	if (weapon->Ammo1 != NULL)
		SERVERCOMMANDS_GiveInventory(ULONG(playernum), weapon->Ammo1);
	if (weapon->Ammo2 != NULL && weapon->Ammo2 != weapon->Ammo1)
		SERVERCOMMANDS_GiveInventory(ULONG(playernum), weapon->Ammo2);
}

void SendPlayerArmor(int playernum)
{
	if (zx::net::IsServer())
		SERVERCOMMANDS_SetPlayerArmor(ULONG(playernum));
}

}} // namespace zx::netreplication
