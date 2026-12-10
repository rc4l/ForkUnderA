version "4.15.1"

// [rc4l] An item that keeps to itself as UZDoom's items do, never calling Super: it halves the damage its owner takes, counts its effects and its owner's death, and lets every other item take what it does not.
class TrialCharm : Inventory
{
	int effects;

	Default
	{
		Inventory.MaxAmount 5;
	}

	override bool HandlePickup(Inventory item)
	{
		TrialInventoryHandler.Get().handled++;
		return false;
	}

	override void DoEffect()
	{
		effects++;
	}

	override void ModifyDamage(int damage, Name damageType, out int newdamage, bool passive, Actor inflictor, Actor source, int flags, double angle)
	{
		if (!passive) return;
		newdamage = damage / 2;
		let counts = TrialInventoryHandler.Get();
		counts.modified++;
		counts.damageSource = source;
	}

	override void AbsorbDamage(int damage, Name damageType, out int newdamage, Actor inflictor, Actor source, int flags, double angle)
	{
		TrialInventoryHandler.Get().absorbed++;
	}

	override void OwnerDied()
	{
		TrialInventoryHandler.Get().deaths++;
	}
}

// [rc4l] An item that adds to FUA's C++ through Super: its copy, its owner coming and going, and its stacking.
class TrialAmulet : Inventory
{
	Default
	{
		Inventory.MaxAmount 3;
	}

	override Inventory CreateCopy(Actor other)
	{
		TrialInventoryHandler.Get().copies++;
		return Super.CreateCopy(other);
	}

	override void AttachToOwner(Actor other)
	{
		Super.AttachToOwner(other);
		TrialInventoryHandler.Get().attaches++;
	}

	override void DetachFromOwner()
	{
		TrialInventoryHandler.Get().detaches++;
		Super.DetachFromOwner();
	}

	override bool HandlePickup(Inventory item)
	{
		return Super.HandlePickup(item);
	}
}

// [rc4l] An item with nothing of its own, which the chain must reach past the charm.
class TrialToken : Inventory
{
	Default
	{
		Inventory.MaxAmount 10;
	}
}

// [rc4l] An item the player holds, which script then takes away: its client must lose it too.
class TrialBadge : Inventory
{
	Default
	{
		Inventory.MaxAmount 10;
	}
}

// [rc4l] An inventory bar item the player's amount of is set outright, through the library's SetInventory.
class TrialRing : Inventory
{
	Default
	{
		Inventory.MaxAmount 5;
		+INVENTORY.INVBAR
	}
}

// [rc4l] An item used up as it is picked up, through the engine's own pickup.
class TrialSnack : Inventory
{
	Default
	{
		+INVENTORY.AUTOACTIVATE
	}

	override bool TryPickup(in out Actor toucher)
	{
		TrialInventoryHandler.Get().tries++;
		return Super.TryPickup(toucher);
	}

	override bool Use(bool pickup)
	{
		TrialInventoryHandler.Get().uses++;
		return true;
	}
}

// [rc4l] A health pickup of the engine's C++ class, whose script TryPickup runs first and then heals through Super; it heals the dummy, since netplay clients play in god mode.
class TrialStim : Health
{
	Default
	{
		Inventory.Amount 7;
	}

	override bool TryPickup(in out Actor toucher)
	{
		TrialInventoryHandler.Get().healthTries++;
		return Super.TryPickup(toucher);
	}
}

class TrialDummy : Actor
{
	Default
	{
		Health 100;
		Radius 16;
		Height 56;
		+SHOOTABLE
		+NOGRAVITY
		+DONTTHRUST
		+NOBLOOD
	}

	States
	{
	Spawn:
		TNT1 A -1;
		Stop;
	Death:
		TNT1 A -1;
		Stop;
	}
}

class TrialInventoryHandler : EventHandler
{
	int handled, modified, absorbed, deaths, copies, attaches, detaches, tries, uses, healthTries;
	Actor damageSource;
	Actor dummy, shooter;
	TrialCharm charm;
	int age, effectsSeen, healthBefore;
	bool entered;
	int playerAge, clipBefore;

	static TrialInventoryHandler Get()
	{
		return TrialInventoryHandler(EventHandler.Find("TrialInventoryHandler"));
	}

	void Check(String name, bool ok)
	{
		Console.Printf("zstrial %s %s", name, ok ? "pass" : "fail");
	}

	int Count(Actor owner, Class<Inventory> type)
	{
		int n = 0;
		for (Inventory item = owner.Inv; item != null; item = item.Inv) if (item.GetClass() == type) n++;
		return n;
	}

	// [rc4l] The player's steps count from its entering, after which a hosted client's pawn is no longer replaced.
	override void PlayerEntered(PlayerEvent e)
	{
		if (e.PlayerNumber == 0) entered = true;
	}

	// [rc4l] The player's held items, which script changes after the engine gave them: its client must end up holding the same.
	void PlayerTick()
	{
		let pawn = players[0].mo;
		playerAge++;
		if (playerAge == 2)
		{
			pawn.GiveInventory("TrialToken", 5);
			pawn.GiveInventory("TrialBadge", 1);
			clipBefore = pawn.CountInv("Clip");
			pawn.GiveAmmo("Clip", 10);
			pawn.SetInventory("TrialRing", 3);
		}
		else if (playerAge == 4)
		{
			pawn.FindInventory("TrialToken").Amount = 2;
			pawn.FindInventory("TrialBadge").Destroy();
			pawn.TakeInventory("Clip", 7, true);
			pawn.SetInventory("TrialRing", 1);
		}
		else if (playerAge == 6)
		{
			Check("held", pawn.CountInv("TrialToken") == 2 && pawn.FindInventory("TrialBadge") == null);
			Check("helpers", pawn.CountInv("Clip") == clipBefore + 3 && pawn.CountInv("TrialRing") == 1 && pawn.FirstInv() is "TrialRing");
		}
	}

	// [rc4l] Counts from the first tic a player stands in the level, which on a server comes after its clients join.
	override void WorldTick()
	{
		if (entered && playeringame[0] && players[0].mo != null && playerAge < 6) PlayerTick();
		if (dummy == null && (!playeringame[0] || players[0].mo == null)) return;
		age++;
		let pawn = players[0].mo;
		if (age == 2)
		{
			dummy = Actor.Spawn("TrialDummy", pawn.pos + (128, 0, 0));
			shooter = Actor.Spawn("TrialDummy", pawn.pos + (128, 64, 0));
			dummy.GiveInventory("TrialToken", 1);
			dummy.GiveInventory("TrialCharm", 1);
			dummy.GiveInventory("TrialAmulet", 1);
			dummy.GiveInventory("TrialAmulet", 1);
			dummy.GiveInventory("TrialToken", 2);
			dummy.GiveInventory("TrialSnack", 1);
			charm = TrialCharm(dummy.FindInventory("TrialCharm"));
		}
		else if (age == 4)
		{
			effectsSeen = charm.effects;
			dummy.DamageMobj(shooter, shooter, 20, 'None');
			healthBefore = dummy.health;
			let stim = Inventory(Actor.Spawn("TrialStim", dummy.pos));
			stim.CallTryPickup(dummy);
		}
		else if (age == 6)
		{
			let token = dummy.FindInventory("TrialToken");
			let amulet = dummy.FindInventory("TrialAmulet");
			Check("chain", handled >= 3 && Count(dummy, "TrialToken") == 1 && token != null && token.Amount == 3);
			Check("super", Count(dummy, "TrialAmulet") == 1 && amulet != null && amulet.Amount == 2 && copies >= 1 && attaches >= 1);
			Check("effect", charm.effects > effectsSeen);
			Check("damage", healthBefore == 90 && modified == 1 && damageSource == shooter);
			Check("absorb", absorbed == 1);
			Check("use", uses == 1 && tries == 1 && dummy.FindInventory("TrialSnack") == null);
			Check("health", healthTries == 1 && dummy.health == healthBefore + 7);
			amulet.Destroy();
			Check("detach", detaches == 1 && dummy.FindInventory("TrialAmulet") == null);
			dummy.DamageMobj(null, null, 1000, 'None');
		}
		else if (age == 8)
		{
			Check("died", deaths == 1);
		}
		if (age >= 8 && playerAge == 6)
		{
			Console.Printf("zstrial done");
			playerAge++;
		}
	}
}
