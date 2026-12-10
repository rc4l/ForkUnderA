version "4.15.1"

// [rc4l] The actor under test: overrides with Super calls, script fields of each kind, and an anonymous state function.
class TrialActor : Actor
{
	int ticks;
	int stateCalls;
	int damageTaken;
	bool born;
	double weight;
	String label;
	Name tag2;
	vector3 start;
	Array<int> history;
	Map<int, int> counts;
	Actor buddy;

	Default
	{
		Health 100;
		Radius 16;
		Height 56;
		+SHOOTABLE
		+NOGRAVITY
	}

	States
	{
	Spawn:
		TNT1 A 1 { stateCalls++; }
		Loop;
	}

	override void PostBeginPlay()
	{
		Super.PostBeginPlay();
		born = true;
		weight = 2.5;
		label = "born";
		tag2 = 'Trial';
		start = pos;
		history.Push(7);
		counts.Insert(1, 10);
	}

	override void Tick()
	{
		Super.Tick();
		ticks++;
	}

	override int DamageMobj(Actor inflictor, Actor source, int damage, Name mod, int flags, double angle)
	{
		damageTaken += damage;
		history.Push(damage);
		return Super.DamageMobj(inflictor, source, damage, mod, flags, angle);
	}

	virtual int Kind()
	{
		return 1;
	}
}

// [rc4l] Summoned by the runner: drives TrialActor and its DECORATE child, prints each check, and prints its state at a fixed age for the save and load check.
class TrialActorRunner : Actor
{
	TrialActor subject;
	TrialActor child;
	int age;
	int ticksSeen;
	int callsSeen;
	int dealt;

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

	void Check(String name, bool ok)
	{
		Console.Printf("zstrial %s %s", name, ok ? "pass" : "fail");
	}

	override void Tick()
	{
		Super.Tick();
		age++;
		if (age == 1)
		{
			subject = TrialActor(Spawn("TrialActor", pos));
			child = TrialActor(Spawn("TrialActorChild", pos + (0, 0, 64)));
		}
		else if (age == 3)
		{
			Check("postbeginplay", subject.born && subject.start == subject.pos);
			Check("defaults", subject.health == 100 && subject.radius == 16 && subject.height == 56 && subject.bShootable);
			Check("decorate_child", child != null && child.health == 50 && child.born);
			Check("string_name", subject.label == "born" && subject.tag2 == 'Trial' && subject.weight == 2.5);
			Check("array_map", subject.history.Size() == 1 && subject.history[0] == 7 && subject.counts.Get(1) == 10);
			Check("virtual", subject.Kind() == 1 && child.Kind() == 1);
			subject.buddy = child;
		}
		else if (age == 5)
		{
			dealt = subject.DamageMobj(self, self, 20, 'None', DMG_THRUSTLESS);
			Check("damage", dealt == 20 && subject.health == 80 && subject.damageTaken == 20 && subject.history.Size() == 2);
		}
		else if (age == 10)
		{
			ticksSeen = subject.ticks;
			callsSeen = subject.stateCalls;
			subject.angle = 90;
			subject.SetOrigin(subject.pos + (16, 0, 0), false);
		}
		else if (age == 11)
		{
			Check("tick_override", subject.ticks == ticksSeen + 1 && child.ticks > 0);
			Check("state_function", subject.stateCalls == callsSeen + 1 && child.stateCalls > 0);
			Check("angle", subject.angle == 90);
			Check("pos", subject.pos.x == subject.start.x + 16 && subject.pos.y == subject.start.y);
		}
		else if (age == 30)
		{
			Check("actor_ref", subject.buddy == child);
		}
		else if (age == 120)
		{
			Console.Printf("zstrial state health %d", subject.health);
			Console.Printf("zstrial state ticks %d", subject.ticks);
			Console.Printf("zstrial state calls %d", subject.stateCalls);
			Console.Printf("zstrial state fields %s %s %d %d %d", subject.label, subject.tag2, subject.history.Size(), subject.counts.Get(1), subject.buddy == child);
			Console.Printf("zstrial state moved %d %d", subject.pos.x - subject.start.x, subject.angle);
			Console.Printf("zstrial state child %d %d", child.health, child.ticks);
		}
		else if (age == 130)
		{
			Console.Printf("zstrial done");
		}
	}
}
