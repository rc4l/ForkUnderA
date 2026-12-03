// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-uzdoom/computation/itemflags_compute.h"

namespace zx { namespace decorateuzdoom {

bool ComputeDropLowersWeapon(bool alive, bool noDeathDeselect)
{
	return alive || !noDeathDeselect;
}

bool ComputeReadsWeaponInput(bool alive, bool hasWeapon, bool noDeathInput)
{
	return alive || (hasWeapon && !noDeathInput);
}

int ComputeTeleportFreezeTics(int freezeTime, bool anyNoFreeze)
{
	return freezeTime <= 0 || anyNoFreeze ? 0 : freezeTime;
}

bool ComputePowerupBlinkOff(int effectTics, int threshold, bool noScreenBlink)
{
	return !noScreenBlink && effectTics <= threshold && !(effectTics & 8);
}

bool ComputeDmflagsRemovesItem(bool noHealth, bool noArmor, bool isHealth, bool isArmor)
{
	return (noHealth && isHealth) || (noArmor && isArmor);
}

}} // namespace zx::decorateuzdoom
