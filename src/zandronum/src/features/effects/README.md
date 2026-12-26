# features/effects

`FUA_EFFECT`: an actor a mod marks as purely cosmetic (a spark, a trail, a puff) is kept as a small record in a pool
instead of a thinker. Records tick in one loop after the thinkers, move with a light line and plane trace, and reach the
renderer as extra actor records in the render copy. The server never holds one.

## For modders

```
ACTOR SparkRed
{
	FUA_EFFECT
	-NOGRAVITY        // the combo sets it; a falling spark takes it off again
	+MISSILE
	+HEXENBOUNCE
	BounceFactor 0.3
	Gravity 0.2
	RenderStyle Add
	States
	{
	Spawn:
		SPKR A 2 Bright A_FadeOut(0.05)
		Loop
	Death:
		SPKR B 3 Bright
		Stop
	}
}
```

- `FUA_EFFECT` is a flag combo like `MONSTER` and `PROJECTILE`. It sets `CLIENTSIDEONLY`, `NOBLOCKMAP`, `NOGRAVITY`,
  `NOTELEPORT`, `DONTSPLASH` and `NOTONAUTOMAP`, and marks the class. A `-FLAG` after it takes any of them off again.
  A subclass inherits the mark.
- Spawn it as usual: `A_SpawnItemEx`, `A_CustomMissile`, `A_SpawnItem` or ACS. It is an actor until its first tick, so
  every spawn rule works unchanged. At that tick it becomes a record, unless it has a TID, a lasting reference
  (`FUA_NEWREF`; a `FUA_TEMPREF` one has ended by then) or a master, which something could still reach it by, a tracer
  its class's actions could follow (`A_SetScale`, `A_SetAngle`, `A_SetPitch`, `A_SetRoll`, `A_ScaleVelocity` or
  `A_ChangeVelocity` on a pointer), or an actor material (`features/actormaterials`) other than its class's, which a
  record, drawn with its class's, could not keep.
- A DeHackEd patch marks a thing with `FUA Bits = FUA_EFFECT` (`features/mbf21`), and its frames are judged like a
  DECORATE class's.
- What a record may run is listed in `computation/effects_compute.cpp` (`kActions`):
  - looks: `A_FadeOut/In/To`, `A_SetScale`, `A_SetRoll`, `A_SetAngle`, `A_SetPitch`, `A_SetRenderStyle`,
    `A_SetTranslucent`;
  - motion: `A_ChangeVelocity`, `A_ScaleVelocity`, `A_Stop`, `A_SetGravity`, `A_Gravity`, `A_LowGravity`,
    `A_NoGravity`;
  - flow: `A_Jump`, `A_JumpIf` (with `GetCVar` and the other read-only expressions), `A_SetTics`;
  - checks: `A_CheckSight`, `A_CheckSightOrRange`, `A_CheckRange`, `A_CheckFloor`, `A_CheckCeiling`, from where the
    record stands;
  - sounds: `A_PlaySound`, `A_PlaySoundEx`, `A_StartSound`, `A_StartSoundIfNotSame`, `A_StopSound`, `A_StopSoundEx`,
    `A_StopSounds`, played at the record's spot;
  - scripts: `ACS_NamedExecuteAlways` and `ACS_NamedExecuteWithResult` of a constant name on this map, when the
    script is cosmetic (below);
  - tokens: `A_GiveInventory`, `A_TakeInventory` and `A_JumpIfInventory` of a constant plain `Inventory` class on the
    effect itself, at most four classes, each amount kept in the record;
  - specials: `ThrustThing` and `ThrustThingZ` on itself (a constant TID 0);
  - spawns: `A_SpawnParticle`, plus `A_SpawnItem`, `A_SpawnItemEx`, `A_SpawnObject` and `A_CustomMissile` of a constant
    `FUA_EFFECT` class, the last only aimed along its angle (`CMF_AIMDIRECTION`);
  - endings: `A_Countdown` (Death when `ReactionTime` runs out) and `A_Die`. Both end it as a missile's explosion
    does: it stops, leaves its decal, plays its death sound and enters `Death`.
- A class stays an actor, with one warning at the first map, when it:
  - calls any other action, or a `{ }` block;
  - spawns a class that is not `FUA_EFFECT` (one a class `replaces` is judged by its replacement), or calls `A_CustomMissile` aimed at a pointer, which spawns nothing
    without one and a record keeps none;
  - spawns an `FUA_EFFECT` class that itself stays an actor;
  - has an argument that runs a line special or a script;
  - has a dynamic light (GLDEFS, a state's `Light`);
  - inherits from a native class other than `Actor`;
  - has a rocket or grenade trail;
  - is `+WINDTHRUST`, which wind and currents push, or `+SHOOTABLE`, which shots and blasts hit;
  - plays a sound that may loop (a looping argument or flag, or one given by an expression);
  - runs a script named by an expression, or on another map, or by `ACS_NamedExecute`, whose one-at-a-time rule is
    shared with every actor's scripts;
  - gives, takes or checks an item that is not a plain `Inventory` class, on another actor, or past four classes;
  - or calls any other line special as an action, or a thrust on another TID.
- A script is cosmetic when every path through it finishes at once and touches nothing but its own variables and its
  activator's state: literals, arithmetic, `GetCVar`, branches and switches, and `SetActorState(0, ...)`. Since each
  map brings its own scripts, this is judged at each map's first effect, and a class whose script waits, does anything
  else, or sets another actor's state stays an actor on that map, with one warning; so does a class that spawns it.
  Scripts take their turn after the actors, but a fresh actor's first tic comes after that turn, so a script an effect
  starts in its first tic runs after its next tick, as its actor's would, and one it starts later runs at once, as its
  actor's runs later in the same tic; `ACS_NamedExecuteWithResult` runs at once for both.
  `fua_dev_effects` lists every class's verdict and the pool's counts; `fua_dev_effects list` adds each live effect.
- Geometry:
  - `+NOINTERACTION` only moves.
  - A `+MISSILE` effect traces walls and floor and ceiling heights as a point. It explodes into `Death` where it
    strikes, vanishes into sky unless `+SKYEXPLODE`, and bounces with the bounce flags (walls, floors, ceilings,
    `BounceFactor`, `WallBounceFactor`, `BounceCount`, `AutoOff`, the Heretic type, `Bounce.*` states).
  - Anything else stops at walls, steps up to `MaxStepHeight`, rests on floors with sector friction, and falls with
    its gravity. A `+CORPSE` effect that lands enters its `Crash` state, as an actor's `Crash` sends it.
  - Both stand on solid 3D floors and stop at their sides, and stop at polyobject walls, which pass through them as
    through their actors.
  - A moving floor or ceiling moves an effect as it moves its actor: only one with `+MOVEWITHSECTOR` or `-NOBLOCKMAP`,
    since `FUA_EFFECT`'s `NOBLOCKMAP` keeps an actor out of `P_ChangeSector`'s walk, and a `+NOINTERACTION` client-side
    one joins no sector's list. A crushed `+CORPSE` effect grinds into its `Crush` state.
  - A scrolling floor carries an effect resting on it, or under its deep water, as `AActor::Tick` carries its actor
    over the sectors it touches; a floating one stays. It stops at a wall rather than sliding along it.
  - Unless `+NOINTERACTION`, it measures its water level after each move as its actor does (deep-water and
    underwater sectors, swimmable 3D floors), so `waterlevel` reads as the actor's would.
  - Not yet: portals, and actors (effects pass through everything; a `+SOLID` effect pushes nothing it rides into).
- A record keeps its user variables (`var int user_...;`) with their values when it became one, and what its scripts
  set; its expressions read them as its actor's would.
- An effect never activates a line, crossed or struck, whether it is a record or still an actor.
- Its random numbers come from a stream of its own (`FuaEffects`), so effects never move the game's draws, and a demo
  plays the same with `fua_effects` on or off. A refused class, and an effect kept an actor by what names it (above),
  draws from the game's streams like any actor, since what it does can reach the game.

## How it works

- `effects.cpp`: the pool (`g_pool`), adoption (`TryAdopt`), each record's
  tic (`TickOne`: the interpolation start, the freeze, `Move` and a landed corpse's `Crash`, a NoDelay spawn state, then its tics), and `Take`, its
  render record.
- The pool holds at most `kMaxEffects`. Past that each new record costs the class that grew most since the pool was last
  half empty its oldest one (`Evict`), so a burst of gore thins itself and leaves the snow that was falling before it.
- A resting record looks for a scrolling floor only near one: `MarkScrolling` marks each tic's scrolling sectors in
  `computation/scrollcells_compute.*`, a grid of 128-unit cells.
- An action runs on the class's **stand-in**: one real actor per class, parked out of every ticked and saved thinker
  list (`DThinker::Park`), never linked into the world. `Run` loads the record into it, runs the engine's own
  `SetState` or action, and reads it back. It starts on its class's actor material, which every record draws with. A stand-in that destroys itself ends the record instead. Whatever an action
  spawns loses its pointers to the stand-in, and in the pool's tic an effect of it becomes a record at once.
- `computation/effects_compute.*`: the pure rules: the action list, the verdict, line and plane hits, gravity, plane
  bounces, AutoOff, the bounce sound and friction, 3D floors (`ComputeXFloorPlanes`) and the `PIT_` moves of a moving
  sector (`ComputeRide`), and a carrying floor's scroll (`ComputeTouchedScroll`). They reuse `features/bounce`'s wall bounce and `features/relink-in-place`'s sector-list rule, and `features/compat-rules`' carry.
- `computation/acsscan_compute.*`: the cosmetic-script scan, every path of a script's p-codes in both ACS formats,
  following each stack a branch can bring to a p-code so `SetActorState`'s tid is known on each.
- A move that ends in the subsector it starts in, strictly in front of each of its segs, skips its line trace, a
  subsector being convex, unless the level has polyobjects; the seg test matters past a one-sided wall, where BSP still
  names the subsector beside it.
- `perf.ticprof` reports the pool's tic as `fxpool`.
- Dev tools: `fua_effects 0` keeps every effect an actor, for comparing the two; `fua_dev_effects [list]` reports.
- Tests: `computation/effects_compute_test.cpp`, `computation/acsscan_compute_test.cpp`, `computation/scrollcells_compute_test.cpp`; the `effects` scenario (each
  rule with `fua_effects` on and off, which stream an effect and a refused one draw from, the verdicts after a
  `wad_reload`, range, sight and sound, a map's cosmetic and refused scripts, gravity and tokens, a burst past the limit, and a netgame), `fuabits` (a DeHackEd patch's effects) and `effectspictures` (records drawn as their actors are, on every renderer).

## In-engine hooks

- `thingdef/thingdef_properties.cpp`: the `FUA_EFFECT` property, whose `SetFuaEffect` `d_dehacked.cpp` `PatchThing` calls too; `actor.h` `FUAF_EFFECT`; `info.h`
  `FActorInfo::FuaEffect`, each class's verdict and stand-in.
- `dthinker.cpp`: `TickThinkers` adopts an effect actor after its `PostBeginPlay`, instead of ticking it.
  `DestroyAllThinkers` and `DestroyMostThinkers` call `Clear`, which judges every class at the first map.
  `DThinker::Park` holds the stand-ins.
- `features/net-snapshot/capture.cpp` `AnyReachableState`: walks the frames a class owns or can reach, for its verdict.
- `d_main.cpp` `D_DoomMain`: a restart calls `Forget` before `PClass::ClearRuntimeData` frees the classes.
- `p_tick.cpp` `P_Ticker`: `Tick` after `DThinker::RunThinkers`.
- `p_mobj.cpp`:
  - `AActor::Destroy`: a running stand-in ends its record instead;
  - `AActor::StaticSpawn`: `NoteSpawned`;
  - `AActor::Tick`: an effect actor's `RunScope`, when `DrawsApart` says it could be a record.
- `g_strife/a_strifestuff.cpp` `A_Countdown` and `p_enemy.cpp` `A_Die`: an effect ends as its explosion would.
- `p_spec.cpp` `P_ActivateLine`: an effect activates no line.
- `p_map.cpp` `P_ChangeSector`: `SectorMoved` after its things, so the records it holds and those in the sectors
  holding its 3D floors ride the move.
- `s_sound.cpp` `S_StartSound`: a stand-in's sound plays at its spot, as a point, since the stand-in is no actor the
  sound code can follow.
- `p_acs.cpp`: `P_StartScript` queues a script a stand-in starts in its record's first tic for after the pool's next
  tick (`DeferScript`), and runs any other at once (`ACS_WANTRESULT`), while the stand-in holds the record;
  `DLevelScript::RunScript` opens a `RunScope` for an effect actor's script, which runs later from the scripts'
  thinker, so the states it sets draw from the effects' stream as the record's do.
- `m_random.cpp` `FRandom::operator()` and `Random2`, `sfmt/SFMT.cpp` `GenRand32`: a game stream drawn while an
  effect runs (`g_drawStream`) gives the effects' stream's number.
- `features/gamecopy`: `effects.cpp` installs `Count` and `Take` with `SetExtraActorSource`, and `FillActors`'s
  `AppendExtraActors` adds each record after the actors, first in its sector's list. `CheckBeforeViews` counts them
  apart. `NextSerial` gives each its render id.
- `thingdef/thingdef_codeptr.cpp` `CheckInventory`, `DoGiveInventory`, `DoTakeInventory`: a stand-in's token reads and
  writes its record's amount (`StandInToken`), by `HandlePickup`'s rules.
- `thingdef`: `FStateExpressions::SetParsed` marks a state parameter that calls a special or a script as it is
  parsed, since `ResolveAll` finds it resolved already; the refusal reads it through `SpecialCallOwner`.
