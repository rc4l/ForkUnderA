// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Inventory as script sees it: its fields, and its virtuals, whose script overrides the class's shim runs and whose natives, the overrides' Super, run FUA's C++.

#include <vector>

#include "a_pickups.h"
#include "actor.h"
#include "d_player.h"
#include "gstrings.h"

// [rc4l] DECORATE's action macro of the same name, which the engine headers bring; these natives are the VM's.
#undef DEFINE_ACTION_FUNCTION

#include "features/net-replication/actorstate.h"
#include "features/zscript/zscript.h"
#include "features/zscript/computation/overridemask_compute.h"
#include "features/zscript/interface/overrides.h"
#include "features/zscript/vm/vm.h"

namespace zs {

namespace {

struct BaseCall
{
	const DObject *Self;
	EScriptOverride Which;
};

// [rc4l] The Super calls running now, whose virtual runs the C++ one on its object.
std::vector<BaseCall> BaseCalls;

struct Damage
{
	AActor *Inflictor;
	AActor *Source;
	int Flags;
};

std::vector<Damage> Damages;

bool BaseCalled(const DObject *self, EScriptOverride which)
{
	for (const BaseCall &call : BaseCalls) if (call.Self == self && (call.Which & which)) return true;
	return false;
}

// [rc4l] Reaches AInventory's protected pickup virtuals for their natives, which call them as the C++ caller does.
struct InventoryAccess : AInventory
{
	static bool RunTryPickup(AInventory *item, AActor *&toucher)
	{
		bool (AInventory::*call)(AActor *&) = &InventoryAccess::TryPickup;
		return (item->*call)(toucher);
	}

	static bool RunTryPickupRestricted(AInventory *item, AActor *&toucher)
	{
		bool (AInventory::*call)(AActor *&) = &InventoryAccess::TryPickupRestricted;
		return (item->*call)(toucher);
	}
};

} // namespace

bool RunPlayOverride(DObject *self, EScriptOverride which, std::initializer_list<OverrideArg> args, OverrideResult result)
{
	if (BaseCalled(self, which)) return false;
	AActor *owner = nullptr;
	if (which & SO_PredictedVirtuals) owner = static_cast<AInventory *>(self)->Owner;
	const bool predicted = owner != nullptr && PlayerScriptRunsHere(owner);
	if (!ComputeOverrideRunsHere(PlayCodeRunsHere() || (which & SO_QueryVirtuals) != 0 || predicted, (self->ObjectFlags & OF_ClientSide) != 0)) return false;
	CallOverrideWith(self, which, args, result);
	return true;
}

PlayBaseScope::PlayBaseScope(DObject *self, EScriptOverride which)
{
	BaseCalls.push_back({ self, which });
}

PlayBaseScope::~PlayBaseScope()
{
	BaseCalls.pop_back();
}

bool ChainContinues(const DObject *item)
{
	return !BaseCalled(item, EScriptOverride(SO_InvHandlePickup | SO_InvModifyDamage | SO_InvAbsorbDamage | SO_InvGetSpeedFactor));
}

DamageScope::DamageScope(AActor *inflictor, AActor *source, int flags)
{
	Damages.push_back({ inflictor, source, flags });
}

DamageScope::~DamageScope()
{
	Damages.pop_back();
}

void CurrentDamage(AActor *&inflictor, AActor *&source, int &flags)
{
	const Damage none = { nullptr, nullptr, 0 };
	const Damage &now = Damages.empty() ? none : Damages.back();
	inflictor = now.Inflictor;
	source = now.Source;
	flags = now.Flags;
}

DEFINE_FIELD(AInventory, Owner)
DEFINE_FIELD(AInventory, Amount)
DEFINE_FIELD(AInventory, MaxAmount)
DEFINE_FIELD(AInventory, InterHubAmount)
DEFINE_FIELD(AInventory, RespawnTics)
DEFINE_FIELD(AInventory, Icon)
DEFINE_FIELD(AInventory, DropTime)
DEFINE_FIELD(AInventory, SpawnPointClass)
DEFINE_FIELD(AInventory, PickupFlash)
DEFINE_FIELD(AInventory, PickupSound)
DEFINE_FIELD_BIT(AInventory, ItemFlags, bPickupGood, IF_PICKUPGOOD)
DEFINE_FIELD_BIT(AInventory, ItemFlags, bCreateCopyMoved, IF_CREATECOPYMOVED)
DEFINE_FIELD_BIT(AInventory, ItemFlags, bInitEffectFailed, IF_INITEFFECTFAILED)

// [rc4l] Each virtual's native is its overrides' Super: it runs the C++ virtual of the object's class, its shim stepping aside.
DEFINE_ACTION_FUNCTION(AInventory, Use)
{
	PARAM_SELF_PROLOGUE(AInventory);
	PARAM_BOOL(pickup);
	PlayBaseScope base(self, SO_InvUse);
	ACTION_RETURN_BOOL(self->Use(pickup));
}

DEFINE_ACTION_FUNCTION(AInventory, TryPickup)
{
	PARAM_SELF_PROLOGUE(AInventory);
	PARAM_OUTPOINTER(toucher, AActor *);
	PlayBaseScope base(self, SO_InvTryPickup);
	ACTION_RETURN_BOOL(InventoryAccess::RunTryPickup(self, *toucher));
}

DEFINE_ACTION_FUNCTION(AInventory, TryPickupRestricted)
{
	PARAM_SELF_PROLOGUE(AInventory);
	PARAM_OUTPOINTER(toucher, AActor *);
	PlayBaseScope base(self, SO_InvTryPickupRestricted);
	ACTION_RETURN_BOOL(InventoryAccess::RunTryPickupRestricted(self, *toucher));
}

DEFINE_ACTION_FUNCTION(AInventory, HandlePickup)
{
	PARAM_SELF_PROLOGUE(AInventory);
	PARAM_OBJECT(item, AInventory);
	PlayBaseScope base(self, SO_InvHandlePickup);
	ACTION_RETURN_BOOL(item != nullptr && self->HandlePickup(item));
}

DEFINE_ACTION_FUNCTION(AInventory, CreateCopy)
{
	PARAM_SELF_PROLOGUE(AInventory);
	PARAM_OBJECT(other, AActor);
	PlayBaseScope base(self, SO_InvCreateCopy);
	ACTION_RETURN_OBJECT(self->CreateCopy(other));
}

DEFINE_ACTION_FUNCTION(AInventory, CreateTossable)
{
	PARAM_SELF_PROLOGUE(AInventory);
	PARAM_INT(amount);
	PlayBaseScope base(self, SO_InvCreateTossable);
	ACTION_RETURN_OBJECT(self->CreateTossable(amount));
}

DEFINE_ACTION_FUNCTION(AInventory, AttachToOwner)
{
	PARAM_SELF_PROLOGUE(AInventory);
	PARAM_OBJECT(other, AActor);
	PlayBaseScope base(self, SO_InvAttachToOwner);
	if (other != nullptr) self->AttachToOwner(other);
	return 0;
}

DEFINE_ACTION_FUNCTION(AInventory, DetachFromOwner)
{
	PARAM_SELF_PROLOGUE(AInventory);
	PlayBaseScope base(self, SO_InvDetachFromOwner);
	self->DetachFromOwner();
	return 0;
}

DEFINE_ACTION_FUNCTION(AInventory, DoEffect)
{
	PARAM_SELF_PROLOGUE(AInventory);
	PlayBaseScope base(self, SO_InvDoEffect);
	self->DoEffect();
	return 0;
}

// [rc4l] FUA's C++ carries neither the inflictor nor the source, which DamageScope keeps for the overrides.
DEFINE_ACTION_FUNCTION(AInventory, ModifyDamage)
{
	PARAM_SELF_PROLOGUE(AInventory);
	PARAM_INT(damage);
	PARAM_NAME(damageType);
	PARAM_OUTPOINTER(newdamage, int);
	PARAM_BOOL(passive);
	PlayBaseScope base(self, SO_InvModifyDamage);
	self->ModifyDamage(damage, damageType, *newdamage, passive);
	return 0;
}

DEFINE_ACTION_FUNCTION(AInventory, AbsorbDamage)
{
	PARAM_SELF_PROLOGUE(AInventory);
	PARAM_INT(damage);
	PARAM_NAME(damageType);
	PARAM_OUTPOINTER(newdamage, int);
	PlayBaseScope base(self, SO_InvAbsorbDamage);
	self->AbsorbDamage(damage, damageType, *newdamage);
	return 0;
}

DEFINE_ACTION_FUNCTION(AInventory, GetSpeedFactor)
{
	PARAM_SELF_PROLOGUE(AInventory);
	PlayBaseScope base(self, SO_InvGetSpeedFactor);
	ACTION_RETURN_FLOAT(FIXED2DBL(self->GetSpeedFactor()));
}

DEFINE_ACTION_FUNCTION(AInventory, GetBlend)
{
	PARAM_SELF_PROLOGUE(AInventory);
	PlayBaseScope base(self, SO_InvGetBlend);
	ACTION_RETURN_INT(int(uint32(self->GetBlend())));
}

DEFINE_ACTION_FUNCTION(AInventory, OwnerDied)
{
	PARAM_SELF_PROLOGUE(AInventory);
	PlayBaseScope base(self, SO_InvOwnerDied);
	self->OwnerDied();
	return 0;
}

DEFINE_ACTION_FUNCTION(AInventory, PickupMessage)
{
	PARAM_SELF_PROLOGUE(AInventory);
	PlayBaseScope base(self, SO_InvPickupMessage);
	ACTION_RETURN_STRING(self->PickupMessage());
}

DEFINE_ACTION_FUNCTION(AInventory, PlayPickupSound)
{
	PARAM_SELF_PROLOGUE(AInventory);
	PARAM_OBJECT(toucher, AActor);
	PlayBaseScope base(self, SO_InvPlayPickupSound);
	if (toucher != nullptr) self->PlayPickupSound(toucher);
	return 0;
}

DEFINE_ACTION_FUNCTION(AInventory, DoPickupSpecial)
{
	PARAM_SELF_PROLOGUE(AInventory);
	PARAM_OBJECT(toucher, AActor);
	PlayBaseScope base(self, SO_InvDoPickupSpecial);
	self->DoPickupSpecial(toucher);
	return 0;
}

DEFINE_ACTION_FUNCTION(AInventory, SpecialDropAction)
{
	PARAM_SELF_PROLOGUE(AInventory);
	PARAM_OBJECT(dropper, AActor);
	PlayBaseScope base(self, SO_InvSpecialDropAction);
	ACTION_RETURN_BOOL(self->SpecialDropAction(dropper));
}

// [rc4l] Runs a chain of states with actor as self and the item as invoker, as its Pickup, Use and Drop states run.
DEFINE_ACTION_FUNCTION(ACustomInventory, CallStateChain)
{
	PARAM_SELF_PROLOGUE(ACustomInventory);
	PARAM_OBJECT(actor, AActor);
	PARAM_POINTER(state, FState);
	ACTION_RETURN_BOOL(self->CallStateChain(actor, state));
}

DEFINE_ACTION_FUNCTION(AInventory, ShouldStay)
{
	PARAM_SELF_PROLOGUE(AInventory);
	PlayBaseScope base(self, SO_InvShouldStay);
	ACTION_RETURN_BOOL(self->ShouldStay());
}

DEFINE_ACTION_FUNCTION(AInventory, ShouldRespawn)
{
	PARAM_SELF_PROLOGUE(AInventory);
	PlayBaseScope base(self, SO_InvShouldRespawn);
	ACTION_RETURN_BOOL(self->ShouldRespawn());
}

DEFINE_ACTION_FUNCTION(AInventory, Hide)
{
	PARAM_SELF_PROLOGUE(AInventory);
	PlayBaseScope base(self, SO_InvHide);
	self->Hide();
	return 0;
}

DEFINE_ACTION_FUNCTION(AInventory, DepleteOrDestroy)
{
	PARAM_SELF_PROLOGUE(AInventory);
	PlayBaseScope base(self, SO_InvDepleteOrDestroy);
	self->DepleteOrDestroy();
	return 0;
}

DEFINE_ACTION_FUNCTION(AInventory, DrawPowerup)
{
	PARAM_SELF_PROLOGUE(AInventory);
	PARAM_INT(x);
	PARAM_INT(y);
	UiBaseScope base(self, SO_InvDrawPowerup);
	ACTION_RETURN_BOOL(self->DrawPowerup(x, y));
}

// [rc4l] The C++ helpers UZDoom writes in script, which FUA keeps in its own.
DEFINE_ACTION_FUNCTION(AInventory, BecomeItem)
{
	PARAM_SELF_PROLOGUE(AInventory);
	self->BecomeItem();
	return 0;
}

DEFINE_ACTION_FUNCTION(AInventory, BecomePickup)
{
	PARAM_SELF_PROLOGUE(AInventory);
	self->BecomePickup();
	return 0;
}

DEFINE_ACTION_FUNCTION(AInventory, GoAway)
{
	PARAM_SELF_PROLOGUE(AInventory);
	ACTION_RETURN_BOOL(self->GoAway());
}

DEFINE_ACTION_FUNCTION(AInventory, GoAwayAndDie)
{
	PARAM_SELF_PROLOGUE(AInventory);
	self->GoAwayAndDie();
	return 0;
}

DEFINE_ACTION_FUNCTION(AInventory, DoRespawn)
{
	PARAM_SELF_PROLOGUE(AInventory);
	ACTION_RETURN_BOOL(self->DoRespawn());
}

DEFINE_ACTION_FUNCTION(AInventory, PrevInv)
{
	PARAM_SELF_PROLOGUE(AInventory);
	ACTION_RETURN_OBJECT(self->PrevInv());
}

DEFINE_ACTION_FUNCTION(AInventory, NextInv)
{
	PARAM_SELF_PROLOGUE(AInventory);
	ACTION_RETURN_OBJECT(self->NextInv());
}

// [rc4l] FUA's pickup message print, which the engine keeps to its own file.
DEFINE_ACTION_FUNCTION(AInventory, PrintPickupMessage)
{
	PARAM_PROLOGUE;
	PARAM_BOOL(localview);
	PARAM_STRING(str);
	if (!localview || str.IsEmpty()) return 0;
	const char *text = str[0] == '$' ? GStrings(str.GetChars() + 1) : str.GetChars();
	if (text != nullptr && text[0] != 0) ::Printf(PRINT_LOW, "%s\n", text);
	return 0;
}

// [rc4l] UZDoom's CallTryPickup gives back whether the item was taken and who took it, a morph's new body for one.
DEFINE_ACTION_FUNCTION(AInventory, CallTryPickup)
{
	PARAM_SELF_PROLOGUE(AInventory);
	PARAM_OBJECT(toucher, AActor);
	AActor *taker = toucher;
	const bool taken = toucher != nullptr && self->CallTryPickup(toucher, &taker);
	if (taken) zx::netreplication::SendScriptPickup(self, taker);
	if (numret > 1) ret[1].SetObject(taker);
	if (numret > 0) ret[0].SetInt(taken);
	return numret < 2 ? numret : 2;
}

} // namespace zs
