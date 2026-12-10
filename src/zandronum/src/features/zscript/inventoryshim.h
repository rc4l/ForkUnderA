// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The script shims of FUA's inventory classes: a C++ subclass whose virtuals run a script class's overrides, which a script class overriding one is made as.
#pragma once

#include <type_traits>

#include "g_shared/a_pickups.h"
#include "zstring.h"
#include "features/zscript/zscript.h"

namespace zs {

// [rc4l] The item after item that its owner's chain asks next, as UZDoom's loops ask each item in turn; null at the chain's end.
inline AInventory *NextInChain(AInventory *item)
{
	AInventory *next = item->Inventory;
	return next != nullptr && ChainContinues(item) ? next : nullptr;
}

// [rc4l] T with each Inventory virtual running its script override where the object's class has one; a script's Super reaches T's own.
template<class T> class TInventoryShim : public T
{
public:
	static void Construct(void *mem) { new((EInPlace *)mem) TInventoryShim<T>; }

	bool Use(bool pickup) override
	{
		int result = 0;
		return PlayOverride(this, SO_InvUse, { pickup }, &result) ? result != 0 : T::Use(pickup);
	}

	// [rc4l] An override that does not take the item lets the next item in the chain try, as UZDoom's caller asks every item.
	bool HandlePickup(AInventory *item) override
	{
		int result = 0;
		if (!PlayOverride(this, SO_InvHandlePickup, { (const void *)item }, &result)) return T::HandlePickup(item);
		if (result != 0) return true;
		AInventory *next = NextInChain(this);
		return next != nullptr && next->HandlePickup(item);
	}

	AInventory *CreateCopy(AActor *other) override
	{
		AInventory *result = nullptr;
		return PlayOverride(this, SO_InvCreateCopy, { (const void *)other }, &result) ? result : T::CreateCopy(other);
	}

	AInventory *CreateTossable(int amt) override
	{
		AInventory *result = nullptr;
		return PlayOverride(this, SO_InvCreateTossable, { amt }, &result) ? result : T::CreateTossable(amt);
	}

	void AttachToOwner(AActor *other) override
	{
		if (!PlayOverride(this, SO_InvAttachToOwner, { (const void *)other })) T::AttachToOwner(other);
	}

	void DetachFromOwner() override
	{
		if (!PlayOverride(this, SO_InvDetachFromOwner)) T::DetachFromOwner();
	}

	void DoEffect() override
	{
		if (!PlayOverride(this, SO_InvDoEffect)) T::DoEffect();
	}

	void ModifyDamage(int damage, FName damageType, int &newdamage, bool passive) override
	{
		AActor *inflictor, *source;
		int flags;
		CurrentDamage(inflictor, source, flags);
		if (!PlayOverride(this, SO_InvModifyDamage, { damage, int(damageType.GetIndex()), (const void *)&newdamage, passive, (const void *)inflictor, (const void *)source, flags, 0.0 }))
		{
			T::ModifyDamage(damage, damageType, newdamage, passive);
			return;
		}
		if (AInventory *next = NextInChain(this)) next->ModifyDamage(damage, damageType, newdamage, passive);
	}

	void AbsorbDamage(int damage, FName damageType, int &newdamage) override
	{
		AActor *inflictor, *source;
		int flags;
		CurrentDamage(inflictor, source, flags);
		if (!PlayOverride(this, SO_InvAbsorbDamage, { damage, int(damageType.GetIndex()), (const void *)&newdamage, (const void *)inflictor, (const void *)source, flags, 0.0 }))
		{
			T::AbsorbDamage(damage, damageType, newdamage);
			return;
		}
		if (AInventory *next = NextInChain(this)) next->AbsorbDamage(damage, damageType, newdamage);
	}

	// [rc4l] The override's factor times the rest of the chain's, as UZDoom multiplies every item's.
	fixed_t GetSpeedFactor() override
	{
		double result = 1;
		if (!PlayOverride(this, SO_InvGetSpeedFactor, {}, &result)) return T::GetSpeedFactor();
		AInventory *next = NextInChain(this);
		return FixedMul(FLOAT2FIXED(result), next != nullptr ? next->GetSpeedFactor() : FRACUNIT);
	}

	PalEntry GetBlend() override
	{
		int result = 0;
		return PlayOverride(this, SO_InvGetBlend, {}, &result) ? PalEntry(uint32(result)) : T::GetBlend();
	}

	void OwnerDied() override
	{
		if (!PlayOverride(this, SO_InvOwnerDied)) T::OwnerDied();
	}

	// [rc4l] The override's message lives until the next one, as the engine prints it at once.
	const char *PickupMessage() override
	{
		static FString message;
		FString result;
		if (!PlayOverride(this, SO_InvPickupMessage, {}, &result)) return T::PickupMessage();
		message = result;
		return message.GetChars();
	}

	void PlayPickupSound(AActor *toucher) override
	{
		if (!PlayOverride(this, SO_InvPlayPickupSound, { (const void *)toucher })) T::PlayPickupSound(toucher);
	}

	void DoPickupSpecial(AActor *toucher) override
	{
		if (!PlayOverride(this, SO_InvDoPickupSpecial, { (const void *)toucher })) T::DoPickupSpecial(toucher);
	}

	bool SpecialDropAction(AActor *dropper) override
	{
		int result = 0;
		return PlayOverride(this, SO_InvSpecialDropAction, { (const void *)dropper }, &result) ? result != 0 : T::SpecialDropAction(dropper);
	}

	bool ShouldStay() override
	{
		int result = 0;
		return PlayOverride(this, SO_InvShouldStay, {}, &result) ? result != 0 : T::ShouldStay();
	}

	bool ShouldRespawn() override
	{
		int result = 0;
		return PlayOverride(this, SO_InvShouldRespawn, {}, &result) ? result != 0 : T::ShouldRespawn();
	}

	void Hide() override
	{
		if (!PlayOverride(this, SO_InvHide)) T::Hide();
	}

	void DepleteOrDestroy() override
	{
		if (!PlayOverride(this, SO_InvDepleteOrDestroy)) T::DepleteOrDestroy();
	}

	bool DrawPowerup(int x, int y) override
	{
		int result = 0;
		return UiOverride(this, SO_InvDrawPowerup, { x, y }, &result) ? result != 0 : T::DrawPowerup(x, y);
	}

protected:
	bool TryPickup(AActor *&toucher) override
	{
		int result = 0;
		return PlayOverride(this, SO_InvTryPickup, { (const void *)&toucher }, &result) ? result != 0 : T::TryPickup(toucher);
	}

	bool TryPickupRestricted(AActor *&toucher) override
	{
		int result = 0;
		return PlayOverride(this, SO_InvTryPickupRestricted, { (const void *)&toucher }, &result) ? result != 0 : T::TryPickupRestricted(toucher);
	}
};

// [rc4l] T with Weapon's virtuals running their script overrides too.
template<class T> class TWeaponShim : public TInventoryShim<T>
{
public:
	static void Construct(void *mem) { new((EInPlace *)mem) TWeaponShim<T>; }

	FState *GetReadyState() override
	{
		FState *result = nullptr;
		return PlayOverride(this, SO_WeapGetReadyState, {}, &result) ? result : T::GetReadyState();
	}

	FState *GetUpState() override
	{
		FState *result = nullptr;
		return PlayOverride(this, SO_WeapGetUpState, {}, &result) ? result : T::GetUpState();
	}

	FState *GetDownState() override
	{
		FState *result = nullptr;
		return PlayOverride(this, SO_WeapGetDownState, {}, &result) ? result : T::GetDownState();
	}

	FState *GetAtkState(bool hold) override
	{
		FState *result = nullptr;
		return PlayOverride(this, SO_WeapGetAtkState, { hold }, &result) ? result : T::GetAtkState(hold);
	}

	FState *GetAltAtkState(bool hold) override
	{
		FState *result = nullptr;
		return PlayOverride(this, SO_WeapGetAltAtkState, { hold }, &result) ? result : T::GetAltAtkState(hold);
	}

	void EndPowerup() override
	{
		if (!PlayOverride(this, SO_WeapEndPowerup)) T::EndPowerup();
	}

	bool CheckAmmo(int fireMode, bool autoSwitch, bool requireAmmo, int ammocount) override
	{
		int result = 0;
		return PlayOverride(this, SO_WeapCheckAmmo, { fireMode, autoSwitch, requireAmmo, ammocount }, &result) ? result != 0 : T::CheckAmmo(fireMode, autoSwitch, requireAmmo, ammocount);
	}

	bool DepleteAmmo(bool altFire, bool checkEnough, int ammouse, bool forceammouse) override
	{
		int result = 0;
		return PlayOverride(this, SO_WeapDepleteAmmo, { altFire, checkEnough, ammouse, forceammouse }, &result) ? result != 0 : T::DepleteAmmo(altFire, checkEnough, ammouse, forceammouse);
	}
};

} // namespace zs

// [rc4l] Every C++ inventory class has a shim, which IMPLEMENT_CLASS registers beside its own constructor, a weapon's running Weapon's virtuals too.
template<class T> struct TScriptShim<T, typename std::enable_if<std::is_base_of<AInventory, T>::value && !std::is_base_of<AWeapon, T>::value>::type>
{
	static constexpr ScriptShimConstructor Get() { return &zs::TInventoryShim<T>::Construct; }
};

template<class T> struct TScriptShim<T, typename std::enable_if<std::is_base_of<AWeapon, T>::value>::type>
{
	static constexpr ScriptShimConstructor Get() { return &zs::TWeaponShim<T>::Construct; }
};
