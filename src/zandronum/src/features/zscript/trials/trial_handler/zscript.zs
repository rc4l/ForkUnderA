version "4.15.1"

// [rc4l] A target the static handler spawns, damages and kills, so each world event has a known count.
class TrialTarget : Actor
{
	Default
	{
		Health 30;
		Radius 16;
		Height 32;
		+SHOOTABLE
		+NOGRAVITY
	}

	States
	{
	Spawn:
		BAL1 A -1;
		Stop;
	}
}

// [rc4l] The per-map handler MAPINFO names, which the static one looks for once the level is up.
class TrialMapHandler : EventHandler
{
	bool loaded;

	override void WorldLoaded(WorldEvent e)
	{
		loaded = true;
	}
}

// [rc4l] The static handler GameInfo adds: it counts the targets' events, gives each entering player items, sets the level's gravity, swaps Zombieman for ShotgunGuy, and prints each check.
class TrialStaticHandler : StaticEventHandler
{
	const TARGET_COUNT = 3;

	bool loaded;
	int spawned, damaged, died;
	int ticsSinceTargets;
	bool targetsUp;
	bool entered, reported;
	Vector3 origin;
	Array<Actor> targets;
	Class<Actor> swapped;

	void Check(String name, bool ok)
	{
		Console.Printf("zstrial %s %s", name, ok ? "pass" : "fail");
	}

	override void WorldLoaded(WorldEvent e)
	{
		loaded = true;
		level.gravity = 400;
	}

	override void PlayerEntered(PlayerEvent e)
	{
		Actor mo = players[e.PlayerNumber].mo;
		if (mo == null) return;
		mo.GiveInventory("Shell", 20);
		mo.GiveInventory("Chainsaw", 1);
		entered = entered || e.PlayerNumber == 0;
	}

	override void CheckReplacement(ReplaceEvent e)
	{
		if (e.Replacee == "Zombieman") e.Replacement = "ShotgunGuy";
	}

	override void WorldThingSpawned(WorldEvent e)
	{
		if (e.Thing is "TrialTarget")
		{
			spawned++;
		}
		else if (e.Thing is "PlayerPawn" && !targetsUp)
		{
			// [rc4l] Once, by the first pawn, as a server may replace a spectator's pawn when it joins.
			targetsUp = true;
			origin = e.Thing.pos;
			for (int i = 0; i < TARGET_COUNT; i++)
			{
				targets.Push(Actor.Spawn("TrialTarget", origin + (128, (i - 1) * 64, 32)));
			}
		}
	}

	override void WorldThingDamaged(WorldEvent e)
	{
		if (e.Thing is "TrialTarget") damaged++;
	}

	override void WorldThingDied(WorldEvent e)
	{
		if (e.Thing is "TrialTarget") died++;
	}

	override void WorldTick()
	{
		if (!targetsUp) return;
		ticsSinceTargets++;
		if (ticsSinceTargets == 10)
		{
			for (int i = 0; i < targets.Size(); i++) targets[i].DamageMobj(null, null, 10, 'None');
		}
		else if (ticsSinceTargets == 15)
		{
			for (int i = 0; i < targets.Size(); i++) targets[i].DamageMobj(null, null, 100, 'None');
		}
		else if (ticsSinceTargets == 20)
		{
			Actor swap = Actor.Spawn("Zombieman", origin + (-128, 0, 0), ALLOW_REPLACE);
			swapped = swap.GetClass();
			swap.Destroy();
		}
		// [rc4l] A server's player enters once its client has loaded, which may come after the targets are done with.
		else if (ticsSinceTargets >= 25 && entered && !reported)
		{
			reported = true;
			let map = TrialMapHandler(EventHandler.Find("TrialMapHandler"));
			Actor player = players[0].mo;
			Check("handlers", loaded && map != null && map.loaded);
			Check("spawned", spawned == TARGET_COUNT);
			Check("damaged", damaged == TARGET_COUNT * 2);
			Check("died", died == TARGET_COUNT);
			Check("items", player != null && player.CountInv("Shell") == 20 && player.CountInv("Chainsaw") == 1);
			Check("level_setting", level.gravity == 400);
			Check("replacement", swapped == "ShotgunGuy");
			Console.Printf("zstrial done");
		}
	}
}
