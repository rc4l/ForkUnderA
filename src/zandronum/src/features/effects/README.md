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
  every spawn rule works unchanged. At that tick it becomes a record, unless it has a TID, a master or a tracer, which
  something could still reach it by.
- What a record may run is listed in `computation/effects_compute.cpp` (`kActions`):
  - looks: `A_FadeOut/In/To`, `A_SetScale`, `A_SetRoll`, `A_SetAngle`, `A_SetPitch`, `A_SetRenderStyle`,
    `A_SetTranslucent`;
  - motion: `A_ChangeVelocity`, `A_ScaleVelocity`, `A_Stop`;
  - flow: `A_Jump`, `A_JumpIf` (with `GetCVar` and the other read-only expressions), `A_SetTics`;
  - spawns: `A_SpawnParticle`, plus `A_SpawnItem`, `A_SpawnItemEx` and `A_CustomMissile` of a constant `FUA_EFFECT` class;
  - endings: `A_Countdown` (Death when `ReactionTime` runs out) and `A_Die`. Both end it as a missile's explosion
    does: it stops, leaves its decal, plays its death sound and enters `Death`.
- A class stays an actor, with one warning at the first map, when it:
  - calls any other action, or a `{ }` block;
  - spawns a class that is not `FUA_EFFECT`;
  - spawns an `FUA_EFFECT` class that itself stays an actor;
  - has an argument that runs a line special or a script;
  - has a dynamic light (GLDEFS, a state's `Light`);
  - inherits from a native class other than `Actor`;
  - or has a rocket or grenade trail.
  `fua_dev_effects` lists every class's verdict and the pool's counts; `fua_dev_effects list` adds each live effect.
- Geometry:
  - `+NOINTERACTION` only moves.
  - A `+MISSILE` effect traces walls and floor and ceiling heights as a point. It explodes into `Death` where it
    strikes, vanishes into sky unless `+SKYEXPLODE`, and bounces with the bounce flags (walls, floors, ceilings,
    `BounceFactor`, `WallBounceFactor`, `BounceCount`, `AutoOff`, the Heretic type, `Bounce.*` states).
  - Anything else stops at walls, steps up to `MaxStepHeight`, rests on floors with sector friction, and falls with
    its gravity.
  - Not yet: polyobjects, 3D floors, portals, moving sectors carrying a resting effect, and actors (effects pass
    through everything).
- An effect never activates a line, crossed or struck, whether it is a record or still an actor.
- Its random numbers come from a stream of its own (`FuaEffects`), so effects never move the game's draws, and a demo
  plays the same with `fua_effects` on or off. A refused class, and an effect kept an actor by a TID, a master or a
  tracer, draws from the game's streams like any actor, since what it does can reach the game.

## How it works

- `effects.cpp`: the pool (`g_pool`, at most `kMaxEffects`, the oldest recycled), adoption (`TryAdopt`), each record's
  tic (`TickOne`: the interpolation start, the freeze, `Move`, a NoDelay spawn state, then its tics), and `Take`, its
  render record.
- An action runs on the class's **stand-in**: one real actor per class, parked out of every ticked and saved thinker
  list (`DThinker::Park`), never linked into the world. `Run` loads the record into it, runs the engine's own
  `SetState` or action, and reads it back. A stand-in that destroys itself ends the record instead. Whatever an action
  spawns loses its pointers to the stand-in, and in the pool's tic an effect of it becomes a record at once.
- `computation/effects_compute.*`: the pure rules: the action list, the verdict, line and plane hits, gravity, plane
  bounces, AutoOff, the bounce sound and friction. They reuse `features/bounce`'s wall bounce.
- Dev tools: `fua_effects 0` keeps every effect an actor, for comparing the two; `fua_dev_effects [list]` reports.
- Tests: `computation/effects_compute_test.cpp`; the `effects` scenario (each rule with `fua_effects` on and off, which
  stream an effect and a refused one draw from, the verdicts after a `wad_reload`, and a netgame) and `effectspictures` (records drawn as their actors are, on every renderer).

## In-engine hooks

- `thingdef/thingdef_properties.cpp`: the `FUA_EFFECT` property; `actor.h` `FUAF_EFFECT`; `info.h`
  `FActorInfo::FuaEffect`, each class's verdict and stand-in.
- `dthinker.cpp`: `TickThinkers` adopts an effect actor after its `PostBeginPlay`, instead of ticking it.
  `DestroyAllThinkers` and `DestroyMostThinkers` call `Clear`, which judges every class at the first map.
  `DThinker::Park` holds the stand-ins.
- `d_main.cpp` `D_DoomMain`: a restart calls `Forget` before `PClass::ClearRuntimeData` frees the classes.
- `p_tick.cpp` `P_Ticker`: `Tick` after `DThinker::RunThinkers`.
- `p_mobj.cpp`:
  - `AActor::Destroy`: a running stand-in ends its record instead;
  - `AActor::StaticSpawn`: `NoteSpawned`;
  - `AActor::Tick`: an effect actor's `RunScope`, when `DrawsApart` says it could be a record.
- `g_strife/a_strifestuff.cpp` `A_Countdown` and `p_enemy.cpp` `A_Die`: an effect ends as its explosion would.
- `p_spec.cpp` `P_ActivateLine`: an effect activates no line.
- `m_random.cpp` `FRandom::operator()` and `Random2`, `sfmt/SFMT.cpp` `GenRand32`: a game stream drawn while an
  effect runs (`g_drawStream`) gives the effects' stream's number.
- `features/gamecopy`: `effects.cpp` installs `Count` and `Take` with `SetExtraActorSource`, and `FillActors`'s
  `AppendExtraActors` adds each record after the actors, first in its sector's list. `CheckBeforeViews` counts them
  apart. `NextSerial` gives each its render id.
- `thingdef`: `FStateExpressions::SetParsed` marks a state parameter that calls a special or a script as it is
  parsed, since `ResolveAll` finds it resolved already; the refusal reads it through `SpecialCallOwner`.
