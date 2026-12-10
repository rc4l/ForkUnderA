// [rc4l] Ported from uzdoom@da81b347eaa009b5a88a1aaf1d4b9406ffacc05f: wadsrc/static/zscript/actors/inventory/inventory.zs, Inventory as FUA's engine class: its fields FUA's C++ keeps, and its virtuals native, so an override's Super runs FUA's C++ (features/zscript/engine/inventory.cpp), and DepleteBy as script.
/*
** inventory.zs
**
**
**
**---------------------------------------------------------------------------
**
** Copyright 1993-1996 id Software
** Copyright 1999-2016 Marisa Heit
** Copyright 2006-2016 Christoph Oelckers
** Copyright 2017-2025 GZDoom Maintainers and Contributors
** Copyright 2025-2026 UZDoom Maintainers and Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
*/

struct VisStyle
{
	bool			Invert;
	float			Alpha;
	int				RenderStyle;
}

class Inventory : Actor native
{
	const BLINKTHRESHOLD = (4*32);
	const BONUSADD = 6;

	native Actor Owner;						// Who owns this item? NULL if it's still a pickup.
	native int Amount;						// Amount of item this instance has
	native int MaxAmount;					// Max amount of item this instance can have
	native int InterHubAmount;				// Amount of item that can be kept between hubs or levels
	native int RespawnTics;					// Tics from pickup time to respawn time
	native TextureID Icon;					// Icon to show on status bar or HUD
	native int DropTime;					// Countdown after dropping
	native Class<Actor> SpawnPointClass;	// For respawning like Heretic's mace
	native Class<Actor> PickupFlash;		// actor to spawn as pickup flash
	native Sound PickupSound;
	native bool bPickupGood;
	native bool bCreateCopyMoved;
	native bool bInitEffectFailed;

	native static void PrintPickupMessage (bool localview, String str);

	native bool DoRespawn ();
	native void BecomeItem ();
	native void BecomePickup ();
	native bool, Actor CallTryPickup(Actor toucher);
	protected native bool GoAway ();
	protected native void GoAwayAndDie ();
	native clearscope Inventory NextInv () const;
	native clearscope Inventory PrevInv ();

	native virtual Inventory CreateCopy (Actor other);
	native virtual bool HandlePickup (Inventory item);
	native virtual protected bool TryPickup (in out Actor toucher);
	native virtual bool ShouldStay ();
	native virtual bool TryPickupRestricted (in out Actor toucher);
	native virtual void AttachToOwner (Actor other);
	native virtual void DetachFromOwner ();
	native virtual Inventory CreateTossable (int amt = -1);
	native virtual String PickupMessage ();
	native virtual void DepleteOrDestroy ();
	native virtual void DoEffect();
	native virtual void Hide ();
	native virtual bool ShouldRespawn ();
	native virtual void ModifyDamage(int damage, Name damageType, out int newdamage, bool passive, Actor inflictor = null, Actor source = null, int flags = 0, double angle = 0.0);
	native virtual bool Use (bool pickup);
	native virtual double GetSpeedFactor();
	native virtual void OwnerDied();
	native virtual Color GetBlend ();
	native virtual void DoPickupSpecial (Actor toucher);
	native virtual void PlayPickupSound (Actor toucher);
	native virtual ui version("2.4") bool DrawPowerup(int x, int y);
	native virtual void AbsorbDamage (int damage, Name damageType, out int newdamage, Actor inflictor = null, Actor source = null, int flags = 0, double angle = 0.0);
	native virtual bool SpecialDropAction (Actor dropper);

	//===========================================================================
	//
	// Inventory :: DepleteBy
	//
	// Handles item depletion when using or taking items
	//
	//===========================================================================

	virtual void DepleteBy(int by)
	{
		if (by < 1 || amount < 1 || by >= amount)
		{
			DepleteOrDestroy();
		}
		else
		{
			amount -= by;
		}
	}
}
