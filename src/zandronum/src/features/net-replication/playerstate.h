// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MobiusU9B
//
// [MobiusU9B] net-replication's public header for players: what a server sends of one whose state a script changed.

#ifndef ZX_PLAYERSTATE_H
#define ZX_PLAYERSTATE_H

#include "name.h"

class AInventory;
class AWeapon;

namespace zx { namespace netreplication {

// [MobiusU9B] Send a player's changed user cvar to every client at once, so a client script the server starts later in the tic reads the new value.
void SendUserCVar(int playernum, FName name);

// [rc4l] A player's selected inventory item that a script changed: on a server, sent to every client.
void SendSelectedInventory(int playernum, const AInventory *item, bool showInventoryBar);

// [Doruk-Aksoy] A player's sound class a script changed (APROP_SoundClass): on a server, sent to every client, which pick a player's sounds themselves.
void SendPlayerSoundClass(int playernum);

// [Doruk-Aksoy] A player's weapon ammo a codepointer spent: on a server, each of the weapon's ammo types sent to every client.
void SendWeaponAmmo(int playernum, AWeapon *weapon);

// [Doruk-Aksoy] A player's armour a codepointer gave outside a pickup: on a server, its amount and icon sent to the clients allowed to know it.
void SendPlayerArmor(int playernum);

}} // namespace zx::netreplication

#endif // ZX_PLAYERSTATE_H
