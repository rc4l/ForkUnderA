// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_ITEMFLAGS_COMPUTE_H
#define ZX_ITEMFLAGS_COMPUTE_H

namespace zx { namespace decorateuzdoom {

// [Doruk-Aksoy] Whether P_DropWeapon lowers the weapon, which WEAPON.NODEATHDESELECT stops for a dead holder (UZDoom's PlayerPawn.DropWeapon).
bool ComputeDropLowersWeapon(bool alive, bool noDeathDeselect);

// [Doruk-Aksoy] Whether a tic reads the weapon's switch, fire and buttons, which a dead holder does only with a weapon lacking WEAPON.NODEATHINPUT (UZDoom's TickPSprites).
bool ComputeReadsWeaponInput(bool alive, bool hasWeapon, bool noDeathInput);

// [Doruk-Aksoy] The tics a teleport freezes a player for, none once Player.TeleportFreezeTime is 0 or an item carries INVENTORY.NOTELEPORTFREEZE (uzdoom@b6d0d5008e).
int ComputeTeleportFreezeTics(int freezeTime, bool anyNoFreeze);

// [Doruk-Aksoy] Whether a running-out powerup's screen effect is off this tic of its blink, never with INVENTORY.NOSCREENBLINK.
bool ComputePowerupBlinkOff(int effectTics, int threshold, bool noScreenBlink);

// [Doruk-Aksoy] Whether DF_NO_HEALTH or DF_NO_ARMOR removes a map's item, by its INVENTORY.ISHEALTH and ISARMOR flags (uzdoom@12915b5f6e).
bool ComputeDmflagsRemovesItem(bool noHealth, bool noArmor, bool isHealth, bool isArmor);

}} // namespace zx::decorateuzdoom

#endif // ZX_ITEMFLAGS_COMPUTE_H
