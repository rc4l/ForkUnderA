version "4.15.1"

// [rc4l] A client-side thinker that counts its own tics wherever it was made.
class TrialGlow : Thinker
{
	int ticks;

	override void Tick()
	{
		ticks++;
	}
}

// [rc4l] A client-side actor that rises a unit a tic from its first and counts its tics.
class TrialSpark : Actor
{
	int ticks;

	Default
	{
		+CLIENTSIDE;
		+NOINTERACTION;
		+NOGRAVITY;
		Radius 4;
		Height 8;
		RenderStyle "Add";
	}

	States
	{
	Spawn:
		BAL1 A -1 Bright;
		Stop;
	}

	override void PostBeginPlay()
	{
		Super.PostBeginPlay();
		Vel.Z = 1;
	}

	override void Tick()
	{
		Super.Tick();
		ticks++;
	}
}

// [rc4l] Makes one of each from its ui tic and checks them a second later; the world side checks it holds neither, and after a load that none came back.
class TrialCosmeticHandler : StaticEventHandler
{
	ui int uiTicks;
	ui TrialGlow glow;
	ui TrialSpark spark;
	ui double sparkZ;

	override void UiTick()
	{
		if (gamestate != GS_LEVEL || players[consoleplayer].mo == null) return;
		uiTicks++;
		if (uiTicks == 10)
		{
			glow = TrialGlow(Level.CreateClientSideThinker("TrialGlow"));
			spark = TrialSpark(Actor.SpawnClientSide("TrialSpark", players[consoleplayer].mo.pos + (96, 0, 16)));
			if (spark) sparkZ = spark.pos.z;
		}
		if (uiTicks == 45)
		{
			Verdict("thinker", glow && glow.ticks >= 30 && glow.ticks <= 36);
			Verdict("actor", spark && spark.ticks >= 30 && spark.ticks <= 36 && spark.pos.z - sparkZ > 25);
			Verdict("side", glow && spark && glow.IsClientSide() && spark.IsClientSide() && !players[consoleplayer].mo.IsClientSide());
			bool found = ThinkerIterator.Create("TrialGlow", Thinker.MAX_STATNUM + 1, true).Next() == glow
				&& ThinkerIterator.Create("TrialSpark", Thinker.MAX_STATNUM + 1, true).Next(true) == spark
				&& ThinkerIterator.Create("TrialGlow").Next() == null
				&& ThinkerIterator.Create("TrialSpark").Next() == null;
			Verdict("iterator", glow && spark && found);
			Console.Printf("zstrial done");
		}
	}

	override void WorldTick()
	{
		if (Level.maptime % 35 == 0) Console.Printf("zstrial state worldside %d", WorldSide());
		if (Level.maptime == 70)
		{
			Verdict("world", WorldSide() == 0);
			Console.Printf("zstrial done");
		}
	}

	override void WorldLoaded(WorldEvent e)
	{
		if (!e.IsSaveGame) return;
		bool none = ThinkerIterator.Create("TrialGlow", Thinker.MAX_STATNUM + 1, true).Next() == null
			&& ThinkerIterator.Create("TrialSpark", Thinker.MAX_STATNUM + 1, true).Next() == null;
		Verdict("saved", none);
	}

	// [rc4l] How many of either the world's own iterators find, which must always be none.
	clearscope int WorldSide()
	{
		int count = 0;
		let glows = ThinkerIterator.Create("TrialGlow");
		while (glows.Next()) count++;
		let sparks = ThinkerIterator.Create("TrialSpark");
		while (sparks.Next()) count++;
		return count;
	}

	clearscope void Verdict(String check, bool passed)
	{
		Console.Printf("zstrial %s %s", check, passed ? "pass" : "fail");
	}
}
