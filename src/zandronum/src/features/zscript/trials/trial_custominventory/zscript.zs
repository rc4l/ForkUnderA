version "4.15.1"

// [rc4l] What the pickups and uses leave on their toucher, so each state's work can be counted.
class TrialMark : Inventory
{
	Default
	{
		Inventory.MaxAmount 100;
	}
}

// [rc4l] A pickup whose state runs on its toucher, with the item as its invoker.
class TrialPotion : CustomInventory
{
	States
	{
	Spawn:
		TNT1 A -1;
		Stop;
	Pickup:
		TNT1 A 0
		{
			let counts = TrialCustomHandler.Get();
			counts.pickupSelf = self;
			counts.pickupInvoker = invoker.GetClassName();
			A_GiveInventory("TrialMark", 2);
		}
		Stop;
	}
}

// [rc4l] A pickup whose state turns its toucher down, so it stays where it lies.
class TrialRefusal : CustomInventory
{
	States
	{
	Spawn:
		TNT1 A -1;
		Stop;
	Pickup:
		TNT1 A 0
		{
			TrialCustomHandler.Get().refusals++;
			return false;
		}
		Stop;
	}
}

// [rc4l] A pickup whose TryPickup override reaches the engine's through Super, which runs its state.
class TrialCharmCI : CustomInventory
{
	override bool TryPickup(in out Actor toucher)
	{
		TrialCustomHandler.Get().tries++;
		return Super.TryPickup(toucher);
	}

	States
	{
	Spawn:
		TNT1 A -1;
		Stop;
	Pickup:
		TNT1 A 0 A_GiveInventory("TrialMark", 1);
		Stop;
	}
}

// [rc4l] An item kept until used, whose use state gives its owner marks and uses it up.
class TrialKit : CustomInventory
{
	Default
	{
		Inventory.MaxAmount 5;
	}

	States
	{
	Spawn:
		TNT1 A -1;
		Stop;
	Use:
		TNT1 A 0
		{
			TrialCustomHandler.Get().useSelf = self;
			A_GiveInventory("TrialMark", 5);
		}
		Stop;
	}
}

// [rc4l] A monster's drop whose drop state runs instead of the item appearing.
class TrialFlare : CustomInventory
{
	States
	{
	Spawn:
		TNT1 A -1;
		Stop;
	Drop:
		TNT1 A 0 { TrialCustomHandler.Get().drops++; }
		Stop;
	}
}

// [rc4l] A monster that drops a flare as it dies.
class TrialDropper : Actor
{
	Default
	{
		Health 10;
		Radius 16;
		Height 56;
		+SHOOTABLE
		+NOGRAVITY
		+NOBLOOD
		DropItem "TrialFlare";
	}

	States
	{
	Spawn:
		TNT1 A -1;
		Stop;
	Death:
		TNT1 A 1 A_NoBlocking;
		TNT1 A -1;
		Stop;
	}
}

class TrialCustomHandler : EventHandler
{
	Actor pickupSelf, useSelf;
	Name pickupInvoker;
	int refusals, tries, drops;
	int age, marksBefore;
	bool entered, pickedUp, refused, chained;
	TrialRefusal refusal;
	Actor dropper;

	static TrialCustomHandler Get()
	{
		return TrialCustomHandler(EventHandler.Find("TrialCustomHandler"));
	}

	void Check(String name, bool ok)
	{
		Console.Printf("zstrial %s %s", name, ok ? "pass" : "fail");
	}

	int Count(Class<Actor> type)
	{
		int n = 0;
		let it = ThinkerIterator.Create(type);
		while (it.Next() != null) n++;
		return n;
	}

	// [rc4l] The player's steps count from its entering, after which a hosted client's pawn is no longer replaced.
	override void PlayerEntered(PlayerEvent e)
	{
		if (e.PlayerNumber == 0) entered = true;
	}

	override void WorldTick()
	{
		if (!entered || !playeringame[0] || players[0].mo == null || age > 4) return;
		age++;
		let pawn = players[0].mo;
		if (age == 2)
		{
			marksBefore = pawn.CountInv("TrialMark");
			pickedUp = Inventory(Actor.Spawn("TrialPotion", pawn.pos)).CallTryPickup(pawn);
			refusal = TrialRefusal(Actor.Spawn("TrialRefusal", pawn.pos + (64, 0, 0)));
			refused = !refusal.CallTryPickup(pawn);
			Inventory(Actor.Spawn("TrialCharmCI", pawn.pos)).CallTryPickup(pawn);
			pawn.GiveInventory("TrialKit", 2);
			pawn.UseInventory(pawn.FindInventory("TrialKit"));
			let potion = CustomInventory(Actor.Spawn("TrialPotion", pawn.pos + (0, 64, 0)));
			chained = potion.CallStateChain(pawn, potion.FindState("Pickup"));
			potion.Destroy();
			dropper = Actor.Spawn("TrialDropper", pawn.pos + (128, 0, 0));
			dropper.DamageMobj(null, null, 1000, 'None');
		}
		else if (age == 4)
		{
			int marks = pawn.CountInv("TrialMark") - marksBefore;
			Check("pickup", pickedUp && pickupSelf == pawn && pickupInvoker == 'TrialPotion' && Count("TrialPotion") == 0);
			Check("refused", refused && refusals == 1 && refusal != null && Count("TrialRefusal") == 1);
			Check("super", tries == 1 && Count("TrialCharmCI") == 0);
			Check("use", useSelf == pawn && pawn.CountInv("TrialKit") == 1);
			Check("chain", chained);
			Check("marks", marks == 2 + 1 + 5 + 2);
			Check("drop", drops == 1 && Count("TrialFlare") == 0);
			Console.Printf("zstrial done");
		}
	}
}
