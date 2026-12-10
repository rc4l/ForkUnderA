version "4.15.1"

// [rc4l] A weapon that reads its own layer, makes an overlay from script, writes its fields, walks the player's layers and keeps a reference to one that ends.
class TrialOverlayGun : Weapon
{
	int fired, readyAfter;
	bool weaponOk, noFlash, made, fieldsOk, ordered, setStateOk, removedOk;
	PSprite kept;

	Default
	{
		Weapon.SelectionOrder 1;
		Weapon.SlotNumber 2;
		+WEAPON.NOAUTOFIRE
		+WEAPON.AMMO_OPTIONAL
	}

	States
	{
	Ready:
		PISG A 1
		{
			let w = player.FindPSprite(PSP_WEAPON);
			if (w != null && w.ID == PSP_WEAPON && w.Caller == invoker && w.Owner.mo == self && w.CurState != null) invoker.weaponOk = true;
			if (invoker.fired == 0) invoker.noFlash = player.FindPSprite(PSP_FLASH) == null;
			if (invoker.fired > 0 && ++invoker.readyAfter == 20) invoker.removedOk = player.FindPSprite(7) == null && invoker.kept == null;
			A_WeaponReady();
		}
		Loop;
	Deselect:
		PISG A 1 A_Lower;
		Loop;
	Select:
		PISG A 1 A_Raise;
		Loop;
	Fire:
		PISG A 1
		{
			invoker.fired++;
			let o = player.GetPSprite(7);
			o.SetState(invoker.ResolveState("Over"));
			o.x = 12;
			o.y = 34;
			o.alpha = 0.5;
			o.rotation = 30;
			o.scale = (2, 0.5);
			o.Coord1 = (3, 4);
			o.bFlip = true;
			invoker.made = o.ID == 7 && o.Caller == invoker;
			invoker.kept = o;
		}
		PISG A 1
		{
			let o = player.FindPSprite(7);
			invoker.fieldsOk = o != null && o.x == 12 && o.y == 34 && o.alpha == 0.5 && o.rotation == 30 && o.scale == (2, 0.5) && o.Coord1 == (3, 4) && o.bFlip && o.CurState == invoker.ResolveState("Over") && o.Frame == 0;
			int last = -0x7fffffff, count = 0;
			bool sorted = true, saw = false;
			for (let p = player.psprites; p != null; p = p.Next)
			{
				if (p.ID <= last) sorted = false;
				if (p.ID == 7) saw = true;
				last = p.ID;
				count++;
			}
			invoker.ordered = sorted && saw && count >= 2;
			if (o != null)
			{
				o.SetState(invoker.ResolveState("Over2"));
				invoker.setStateOk = o.CurState == invoker.ResolveState("Over2") && o.Tics == 4 && o.Frame == 1;
			}
		}
		PISG A 10;
		Goto Ready;
	Over:
		PISF A 6;
		Stop;
	Over2:
		PISF B 4;
		Stop;
	Spawn:
		PIST A -1;
		Stop;
	}
}

class TrialPSpriteHandler : EventHandler
{
	bool entered, told;
	int age;

	void Check(String name, bool ok)
	{
		Console.Printf("zstrial %s %s", name, ok ? "pass" : "fail");
	}

	// [rc4l] The gun once the player entered, since a hosted client's pawn is replaced before that.
	override void PlayerEntered(PlayerEvent e)
	{
		if (e.PlayerNumber != 0) return;
		entered = true;
		players[0].mo.GiveInventory("TrialOverlayGun", 1);
	}

	override void WorldTick()
	{
		if (!entered || told) return;
		age++;
		let gun = TrialOverlayGun(players[0].mo.FindInventory("TrialOverlayGun"));
		if (age < 1000 && (gun == null || gun.readyAfter < 20)) return;
		told = true;
		Check("weapon", gun != null && gun.weaponOk);
		Check("flash", gun != null && gun.noFlash);
		Check("overlay", gun != null && gun.made);
		Check("fields", gun != null && gun.fieldsOk);
		Check("order", gun != null && gun.ordered);
		Check("setstate", gun != null && gun.setStateOk);
		Check("removed", gun != null && gun.removedOk);
		Console.Printf("zstrial done");
	}
}
