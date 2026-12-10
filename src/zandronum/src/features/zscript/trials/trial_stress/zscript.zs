version "4.15.1"

// [rc4l] A mover whose every tic and every collision check runs script.
class StressMover : Actor
{
	int steps;
	double drift;

	Default
	{
		Health 1000000;
		Radius 8;
		Height 16;
		Speed 4;
		+SHOOTABLE
		+SOLID
		+NOBLOOD
	}

	States
	{
	Spawn:
		BAL1 A 1 A_Wander;
		Loop;
	}

	override void Tick()
	{
		Super.Tick();
		steps++;
		drift += sin(steps * 7.0);
	}

	override bool CanCollideWith(Actor other, bool passive)
	{
		return !(other is "StressMover") || (steps & 1) == 0;
	}
}

// [rc4l] A handler on every spawn and every damage event.
class StressHandler : StaticEventHandler
{
	int spawned, damaged;

	override void WorldThingSpawned(WorldEvent e)
	{
		spawned++;
	}

	override void WorldThingDamaged(WorldEvent e)
	{
		damaged++;
	}
}

// [rc4l] Summoned by the scenario: spawns the movers in a grid around itself, wounds a few each tic, and reports once the run has lasted its tics.
class StressRunner : Actor
{
	const COUNT = 2000;
	const COLUMNS = 50;
	const SPACING = 40;
	const WOUNDED = 20;
	const LASTS = 700;

	Array<Actor> movers;
	int age;

	Default
	{
		+NOINTERACTION
		+NOBLOCKMAP
	}

	States
	{
	Spawn:
		TNT1 A -1;
		Stop;
	}

	virtual class<Actor> MoverClass()
	{
		return "StressMover";
	}

	override void Tick()
	{
		Super.Tick();
		age++;
		if (age == 1)
		{
			for (int i = 0; i < COUNT; i++)
			{
				vector3 at = pos + ((i % COLUMNS - COLUMNS / 2) * SPACING, (i / COLUMNS) * SPACING + 200, 0);
				movers.Push(Spawn(MoverClass(), at));
			}
		}
		else if (age < LASTS)
		{
			for (int i = 0; i < WOUNDED; i++)
			{
				Actor m = movers[(age * WOUNDED + i) % movers.Size()];
				if (m != null) m.DamageMobj(self, self, 1, 'None');
			}
		}
		else if (age == LASTS)
		{
			let h = StressHandler(StaticEventHandler.Find("StressHandler"));
			Console.Printf("zstress %s spawned %d damaged %d", MoverClass().GetClassName(), h ? h.spawned : -1, h ? h.damaged : -1);
			Console.Printf("zstrial done");
		}
	}
}

// [rc4l] The same run with the DECORATE twin.
class StressRunnerPlain : StressRunner
{
	override class<Actor> MoverClass()
	{
		return "StressPlain";
	}
}
