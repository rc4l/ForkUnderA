// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] uzdoom@a8e7a7c9c9 inventory_util.zs and actor.zs: the methods that give, take and toss.

#include <cstdlib>

#include "actor.h"
#include "a_pickups.h"
#include "d_player.h"
#include "doomstat.h"
#include "info.h"
#include "p_enemy.h"
#include "p_local.h"
#include "thingdef/thingdef.h"
#include "features/decorate-methods/methodtable.h"
#include "features/decorate-methods/computation/methods_compute.h"
#include "features/net-replication/playerstate.h"

namespace zx { namespace decoratemethods {

namespace {

bool IsInventory(const PClass *type)
{
	return type != NULL && type->IsDescendantOf(RUNTIME_CLASS(AInventory));
}

// [Doruk-Aksoy] uzdoom Inventory.SetGiveAmount, armour's override multiplying what it saves.
void SetGiveAmount(AInventory *item, AActor *receiver, int amount, bool givecheat)
{
	if (item->IsKindOf(RUNTIME_CLASS(ABasicArmorPickup)))
		static_cast<ABasicArmorPickup *>(item)->SaveAmount *= amount;
	else if (item->IsKindOf(RUNTIME_CLASS(ABasicArmorBonus)))
		static_cast<ABasicArmorBonus *>(item)->SaveAmount *= amount;
	else
	{
		const AInventory *held = givecheat ? receiver->FindInventory(item->GetClass()) : NULL;
		const int maxAmount = held != NULL ? held->MaxAmount : static_cast<AInventory *>(item->GetDefault())->MaxAmount;
		item->Amount = ComputeGiveAmount(givecheat, amount, maxAmount);
	}
}

// [Doruk-Aksoy] An item spawned to give, picked up by receiver and sent when side says, destroyed when refused.
bool PickUp(AInventory *item, AActor *receiver, const ChangeSide &side)
{
	if (!item->CallTryPickup(receiver))
	{
		item->Destroy();
		return false;
	}
	if (side.sends)
		zx::netreplication::SendGivenInventory(receiver, item);
	return true;
}

ExpVal GiveInventory(AActor *self, const MethodArgs &a)
{
	const PClass *type = a.Class(0);
	const int amount = a.Int(1);
	const bool givecheat = a.Bool(2);
	const ChangeSide side = ACTION_ChangeSide(self);
	if (!side.runs || !IsInventory(type))
		return BoolResult(false);

	player_t *const player = self->player;
	AWeapon *const savedPending = player != NULL ? player->PendingWeapon : NULL;
	const bool hadWeapon = player == NULL || player->ReadyWeapon != NULL;
	AInventory *item = givecheat ? static_cast<AInventory *>(Spawn(type, self->x, self->y, self->z, NO_REPLACE))
		: static_cast<AInventory *>(Spawn(type, 0, 0, 0, NO_REPLACE));
	item->ClearCounters();
	if (!givecheat || amount > 0)
		SetGiveAmount(item, self, amount, givecheat);
	const bool given = PickUp(item, self, side);
	// [Doruk-Aksoy] A weapon given comes up only when the player held none, as UZDoom's does.
	if (!givecheat && player != NULL && savedPending != NULL && hadWeapon)
		player->PendingWeapon = savedPending;
	return BoolResult(given);
}

ExpVal TakeInventory(AActor *self, const MethodArgs &a)
{
	const PClass *type = a.Class(0);
	const ChangeSide side = ACTION_ChangeSide(self);
	AInventory *item = side.runs && type != NULL ? self->FindInventory(type) : NULL;
	if (item == NULL)
		return BoolResult(false);
	const bool fromdecorate = a.Bool(2);
	const bool infinite = (dmflags & DF_INFINITE_AMMO) || (self->player != NULL && (self->player->cheats & CF_INFINITEAMMO));
	const bool spared = fromdecorate && ComputeTakeSpares(a.Bool(3), infinite, item->IsKindOf(RUNTIME_CLASS(AAmmo)));
	const int held = item->Amount;
	if (!spared)
		P_TakeItemBy(self, item, std::abs(a.Int(1)), side.sends);
	return BoolResult(ComputeTakeResult(fromdecorate, spared, held));
}

ExpVal SetInventory(AActor *self, const MethodArgs &a)
{
	const PClass *type = a.Class(0);
	const ChangeSide side = ACTION_ChangeSide(self);
	if (!side.runs || !IsInventory(type))
		return BoolResult(false);
	return BoolResult(P_SetInventory(self, type, a.Int(1), a.Bool(2), side.sends));
}

ExpVal GiveAmmo(AActor *self, const MethodArgs &a)
{
	const PClass *type = a.Class(0);
	const ChangeSide side = ACTION_ChangeSide(self);
	if (!side.runs || type == NULL || !type->IsDescendantOf(RUNTIME_CLASS(AAmmo)))
		return BoolResult(false);
	AInventory *item = static_cast<AInventory *>(Spawn(type, 0, 0, 0, NO_REPLACE));
	item->Amount = a.Int(1);
	item->flags |= MF_DROPPED;
	return BoolResult(PickUp(item, self, side));
}

ExpVal SetAmmoCapacity(AActor *self, const MethodArgs &a)
{
	const PClass *type = a.Class(0);
	const int amount = a.Int(1);
	const ChangeSide side = ACTION_ChangeSide(self);
	if (!side.runs || !IsInventory(type))
		return IntResult(0);
	AInventory *item = self->FindInventory(type);
	const bool changed = item == NULL || item->MaxAmount != amount;
	if (item != NULL)
		item->MaxAmount = amount;
	else if ((item = self->GiveInventoryType(type)) != NULL)
	{
		item->MaxAmount = amount;
		item->Amount = 0;
	}
	// [Doruk-Aksoy] As ACS SetAmmoCapacity sends it, which gives the client the ammo it lacked.
	if (side.sends && changed && item != NULL && self->player != NULL)
		zx::netreplication::SendAmmoCapacity(int(self->player - players), item);
	return IntResult(0);
}

ExpVal ClearInventory(AActor *self, const MethodArgs &)
{
	if (ACTION_ChangeSide(self).runs)
		self->ClearInventory();
	return IntResult(0);
}

ExpVal TossItem(AActor *self, const MethodArgs &)
{
	if (ACTION_ChangeSide(self).runs)
		P_TossItem(self);
	return IntResult(0);
}

ExpVal GiveBody(AActor *self, const MethodArgs &a)
{
	const ChangeSide side = ACTION_ChangeSide(self);
	const bool healed = side.runs && P_GiveBody(self, a.Int(0), a.Int(1));
	if (healed && side.sends)
		zx::netreplication::SendHealedHealth(self);
	return BoolResult(healed);
}

ExpVal GiveInventoryType(AActor *self, const MethodArgs &a)
{
	const PClass *type = a.Class(0);
	const ChangeSide side = ACTION_ChangeSide(self);
	if (!side.runs || !IsInventory(type))
		return ObjectResult(NULL);
	AInventory *item = self->GiveInventoryType(type);
	if (item != NULL && side.sends)
		zx::netreplication::SendGivenInventory(self, item);
	return ObjectResult(item);
}

const MethodEntry kEntries[] = {
	{ "bool GiveInventory(Class<Inventory> type, int amount, bool givecheat = false)", GiveInventory },
	{ "bool TakeInventory(class<Inventory> itemclass, int amount, bool fromdecorate = false, bool notakeinfinite = false)", TakeInventory },
	{ "bool SetInventory(class<Inventory> itemclass, int amount, bool beyondMax = false)", SetInventory },
	{ "bool GiveAmmo(Class<Ammo> type, int amount)", GiveAmmo },
	{ "void SetAmmoCapacity(class<Ammo> type, int amount)", SetAmmoCapacity },
	{ "void ClearInventory()", ClearInventory },
	{ "void TossItem()", TossItem },
	{ "bool GiveBody(int num, int max = 0)", GiveBody },
	{ "Inventory GiveInventoryType(class<Inventory> itemtype)", GiveInventoryType },
};

} // namespace

const MethodTable kInventoryMethods = { kEntries, sizeof(kEntries) / sizeof(kEntries[0]) };

}} // namespace zx::decoratemethods
