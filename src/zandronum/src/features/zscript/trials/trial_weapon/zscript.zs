version "4.15.1"

// [rc4l] A script pistol: the engine's weapon actions in its states, a script function that fires and counts, and overrides of the C++ weapon's virtuals.
class TrialGun : Weapon
{
	int shots, attacks, effects, depletes, layer;
	Name boltKind;

	Default
	{
		Weapon.SelectionOrder 1;
		Weapon.AmmoType "Clip";
		Weapon.AmmoUse 1;
		Weapon.AmmoGive 20;
		Weapon.SlotNumber 2;
		Inventory.PickupMessage "trial gun";
		+WEAPON.NOAUTOFIRE
	}

	override State GetAtkState(bool hold)
	{
		attacks++;
		return Super.GetAtkState(hold);
	}

	override bool DepleteAmmo(bool altFire, bool checkEnough, int ammouse, bool forceammouse)
	{
		depletes++;
		return Super.DepleteAmmo(altFire, checkEnough, ammouse, forceammouse);
	}

	override void DoEffect()
	{
		Super.DoEffect();
		effects++;
	}

	States
	{
	Ready:
		PISG A 1 A_WeaponReady;
		Loop;
	Deselect:
		PISG A 1 A_Lower;
		Loop;
	Select:
		PISG A 1 A_Raise;
		Loop;
	Fire:
		PISG A 4;
		PISG B 6
		{
			invoker.shots++;
			invoker.layer = OverlayID();
			A_FireBullets(0, 0, 1, 50, "BulletPuff", FBF_USEAMMO | FBF_NORANDOM);
			A_GunFlash();
		}
		PISG C 4;
		PISG B 5 A_ReFire;
		Goto Ready;
	AltFire:
		PISG B 6
		{
			let [bolt, real] = A_FireProjectile("TrialBolt", 0, false);
			invoker.boltKind = bolt ? bolt.GetClassName() : 'None';
		}
		Goto Ready;
	Flash:
		PISF A 7 Bright A_Light1;
		Goto LightDone;
	Spawn:
		PIST A -1;
		Stop;
	}
}

// [rc4l] A slow projectile the alt fire spawns and gets back.
class TrialBolt : Actor
{
	Default
	{
		Radius 4;
		Height 4;
		Speed 1;
		Damage 0;
		Projectile;
	}

	States
	{
	Spawn:
		TNT1 A 10;
		Stop;
	}
}

// [rc4l] A target in front of the player that the shots hit.
class TrialTarget : Actor
{
	Default
	{
		Health 1000;
		Radius 20;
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
	}
}

class TrialWeaponHandler : EventHandler
{
	Actor target;
	int clipBefore;
	bool entered, told;
	int age;

	void Check(String name, bool ok)
	{
		Console.Printf("zstrial %s %s", name, ok ? "pass" : "fail");
	}

	// [rc4l] The gun and a target once the player entered, since a hosted client's pawn is replaced before that.
	override void PlayerEntered(PlayerEvent e)
	{
		if (e.PlayerNumber != 0) return;
		entered = true;
		let pawn = players[0].mo;
		target = Actor.Spawn("TrialTarget", pawn.pos + (Actor.AngleToVector(pawn.angle, 96), 0));
		pawn.GiveInventory("TrialGun", 1);
		clipBefore = pawn.CountInv("Clip");
	}

	override void WorldTick()
	{
		if (!entered || told) return;
		age++;
		let pawn = players[0].mo;
		let gun = TrialGun(pawn.FindInventory("TrialGun"));
		if (age < 1000 && (gun == null || gun.shots < 3 || gun.boltKind == 'None')) return;
		told = true;
		Check("held", gun != null && pawn.player.ReadyWeapon == gun);
		Check("fired", gun != null && gun.shots >= 3 && gun.attacks >= 1);
		Check("ammo", gun != null && pawn.CountInv("Clip") == clipBefore - gun.shots);
		Check("hit", target != null && target.health <= 1000 - 50 * 3);
		Check("effect", gun != null && gun.effects > 0);
		Check("deplete", gun != null && gun.depletes == gun.shots);
		Check("missile", gun != null && gun.boltKind == 'TrialBolt');
		Check("layer", gun != null && gun.layer == PSP_WEAPON);
		Console.Printf("zstrial done");
	}
}
