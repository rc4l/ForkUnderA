version "4.15.1"

// [rc4l] Calls the engine's actions from a state's anonymous function, as a state's own action and from an override: jumps returned as states, a list of labels, and values set through each kind of argument.
class TrialDoer : Actor
{
	int reached;
	bool sized;

	Default
	{
		Health 100;
		Radius 16;
		Height 56;
		+NOGRAVITY
	}

	override void PostBeginPlay()
	{
		Super.PostBeginPlay();
		A_SetSpecies('TrialKind');
	}

	States
	{
	Spawn:
		TNT1 A 1;
		TNT1 A 1 { return A_Jump(256, "Jumped"); }
		TNT1 A -1;
	Jumped:
		TNT1 A 1 { reached |= 1; A_SetTranslucent(0.5); A_SetHealth(42); A_Log("zstrial log pass"); }
		TNT1 A 1 { return A_Jump(256, "Same", "Same"); }
		TNT1 A -1;
	Same:
		TNT1 A 1 { reached |= 2; A_SetAngle(90); sized = A_SetSize(20, 40); }
		TNT1 A 1 A_Jump(256, "Direct");
		TNT1 A -1;
	Direct:
		TNT1 A 1 { reached |= 4; }
		TNT1 A 1 A_FadeOut(0.1, 0);
		TNT1 A -1 { reached |= 8; }
	}
}

// [rc4l] A target that takes the shooter's bullets and keeps standing.
class TrialTarget : Actor
{
	Default
	{
		Health 1000;
		Radius 32;
		Height 56;
		+SHOOTABLE
		+NOGRAVITY
		+DONTTHRUST
	}

	States
	{
	Spawn:
		TNT1 A -1;
		Stop;
	}
}

// [rc4l] A shooter that faces its target and fires the zombieman's attack, a DECORATE action UZDoom writes in script.
class TrialShooter : Actor
{
	Default
	{
		Radius 8;
		Height 56;
		+NOGRAVITY
	}

	States
	{
	Spawn:
		TNT1 A 2;
		TNT1 A 1 A_FaceTarget;
		TNT1 A 1 A_PosAttack;
		TNT1 A -1;
	}
}

class TrialActionsHandler : EventHandler
{
	TrialDoer doer;
	TrialShooter shooter;
	TrialTarget target;

	void Check(String name, bool ok)
	{
		Console.Printf("zstrial %s %s", name, ok ? "pass" : "fail");
	}

	int age;

	// [rc4l] Counts from the first tic a player stands in the level, which on a server comes after its clients join.
	override void WorldTick()
	{
		if (doer == null && (!playeringame[0] || players[0].mo == null)) return;
		age++;
		if (age == 2)
		{
			Vector3 at = players[0].mo.pos;
			doer = TrialDoer(Actor.Spawn("TrialDoer", at + (96, 0, 0)));
			target = TrialTarget(Actor.Spawn("TrialTarget", at + (-96, 96, 0)));
			shooter = TrialShooter(Actor.Spawn("TrialShooter", at + (-96, 48, 0)));
			shooter.target = target;
		}
		else if (age == 40)
		{
			Check("jump", (doer.reached & 1) != 0);
			Check("varargs", (doer.reached & 2) != 0);
			Check("direct", (doer.reached & 12) == 12);
			Check("values", doer.health == 42 && doer.angle == 90 && doer.radius == 20 && doer.height == 40 && abs(doer.alpha - 0.4) < 0.01);
			Check("result", doer.sized);
			Check("override", doer.species == 'TrialKind');
			Check("monster", target.health < 1000);
			Console.Printf("zstrial done");
		}
	}
}
