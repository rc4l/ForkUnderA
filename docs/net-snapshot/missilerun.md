# missilerun: a player's missile over the tics its shooter was behind

Covers: src/zandronum/src/features/net-snapshot/missilerun.h, src/zandronum/src/features/net-snapshot/missilerun.cpp, src/zandronum/src/features/net-snapshot/computation/missilerun_compute.h, src/zandronum/src/features/net-snapshot/computation/missilerun_compute.cpp, src/zandronum/src/features/net-snapshot/computation/missilerun_compute_test.cpp

## Responsibility

A level-3 player fires at the others where their screen draws them, some tics behind the server. A
hitscan shot is traced there (`UNLAGGED_Reconcile`); a missile is run through those tics as it is
fired, with each player where they were drawn, and flies on in the present from there.

`sv_unlaggedmissiles` is the most tics that may be, up to 34 (`UNLAGGEDTICS` less one), which it is
by default, and 0 for none. `ShotRuns` answers for a missile fired now, by the setting and the flags
below, and `ShotRunsOn` whether past its death.

## Which missiles

A level-3 client's player's, fired by the player's own code: the player is the one ticking, or
nobody is. One a missile, a monster or a script fires for them leaves the present, as does a bot's,
one of a class the snapshot doesn't carry at level 3, one fired in a time freeze, and all of them
under `sv_nounlagged` or for a player with `cl_unlagged` off (`UNLAGGED_MayRun`). Monsters stand
where they stand now throughout, as they do for a hitscan shot.

## The tics

`ComputeRunPlan` takes the tic the shooter's last frame drew the others on (`UNLAGGED_DrawnTic`) and
gives the whole tics from it to now, a half going down. It is held to the shooter's ping, the tics
their command waited in the server's buffer and 7 more (`SNAP_RUN_BUFFER`), which is what a client's
own buffers can add. A command held so is counted, `cut` in `fua_missile_report`
([missilelog.md](missilelog.md)).

At server tic G with n of them, extra tic k stands for tic G - n - 1 + k (`ComputeRunStepTic`), so
the last is the tic before this one, and:
- each other player stands where the shooter drew them, k tics on, up to now
  (`ComputeRunPlayerTic`), by the same places as a hitscan shot's (`PlayerPastAt`);
- each plane that has moved within the slots kept stands where tic echo + k had it
  (`ComputeRunPlaneTic`), the others left alone;
- the shooter stands where they stand now.

They run at the missile's first tick, before it (`RunMissileTics`). Until then its muzzle check has
the world as the shooter drew it (`MissileLaunch`), so one fired into a player drawn at the muzzle
bursts there, in the present. A player one moves, resizes or kills is left as it left them.

## Its dates

A missile stands as fired n tics ago (`NoteRunStarted`), so its spawn age, its states' ages and what
its events say all count from there (`ActorTic`). One that dies in an extra tic stops there, and its
death is dated to the present (`NoteRunEnded`), so everyone sees all of it; with _UNLAGDEATH the
death's first tics run too.

Its enter tells its flight: how far back the muzzle is and the tics from there
([format.md](format.md), `SNAPGRP_FLIGHT`). Every viewer's new mirror starts at the muzzle and
closes half the distance to its own path each tic, with its trail, its smoke and its spawn states'
marks laid from the muzzle on; one that hit already is drawn along the way to its hit for a tic,
then explodes ([ghostactor.md](ghostactor.md), Missiles run through lag). One destroyed in its extra
tics, or by a zero-tic Death, is still told of by a last record ([ended.md](ended.md)).

The arithmetic (`computation/missilerun_compute.h`):
- `ComputeRunPlan`, `ComputeRunPlayerTic`, `ComputeRunPlaneTic`, `ComputeRunStepTic`,
  `ComputeRunFiredTic`: the above.
- `ComputeFlightQuant`, `ComputeFlightRaw`, `ComputeFlightTics`: a muzzle's distance in the wire's
  half units and back, and the tics an enter tells, 0 past the horizon a spawn age is sent to.
- `ComputeFlightCut`, `ComputeFlightPack`, `ComputeFlightPackedTics`, `ComputeFlightPackedCut`: what a
  `+RANDOMIZE` start took off the missile's first stay (`NoteMissileCut`), and the wire's byte of both,
  so a mirror's replay leaves its first state on the tic the server's missile did.
- `ComputeFlightAt`, `ComputeFlightSlide`, `ComputeFlightSmokeTics`: a place on the way from the
  muzzle, what is left of the slide, and the smoke tics a sliding advance stands for.

## Limits

- The shooter's own client draws its missile when the server's snapshot brings it, a ping after the
  shot, as without this.
- A missile leaves from where the server has the shooter, who may have moved since the frame.
- The tics are whole ones, so a player may be half a tic from where they were drawn, by the
  missile's place in its path.
- What a missile spawns in its extra tics is as old as the present, and the blood of a hit there is
  where the player was drawn.
- The way from the muzzle is drawn straight, for a seeker, a bouncer and a grenade too.
- A plane that starts moving in this very tic is met where it was.
- Mage lightning's `level.time` tests read the present in each extra tic.

## Options for a modder

An action function's flags say how the missile it fires is to be run, by a `ShotOptions` that lasts
until it returns:

| Function | Not run at all | Run on past its death |
|---|---|---|
| `A_SpawnProjectile`, `A_CustomMissile` | `CMF_NOUNLAGGED` 4096 | `CMF_UNLAGDEATH` 512 |
| `A_FireProjectile`, `A_FireCustomMissile` | `FPF_NOUNLAGGED` 8 | `FPF_UNLAGDEATH` 16 |
| `A_SpawnItemEx` | SXF_NOUNLAGGED 1 << 29 | SXF_UNLAGDEATH 1 << 30 |
| `A_ThrowGrenade`, whose `flags` is its sixth argument | `TGR_NOUNLAGGED` 1 | `TGR_UNLAGDEATH` 2 |

The names are Q-Zandronum's. The values are its own where they are free here: its `CMF_NOUNLAGGED`
is `CMF_BADPITCH`'s, and its two `SXF_` ones are UZDoom's.

## API

- `MissileLaunch`, `PlanMissileRun`: a missile at its muzzle planned for, and the world put back
  while it is tried there; or planned for alone, where nothing tries it.
- `RunMissileTics`: a thinker's first tick, which runs a planned missile's extra tics.
- `ActorTic`: the tic an actor is on, gametic but in an extra tic.

`unlagged.cpp` puts the world back: `UNLAGGED_RunBegin`, `UNLAGGED_RunStep` for each tic and
`UNLAGGED_RunEnd`.

## Callers

`P_CheckMissileSpawn` (`p_mobj.cpp`), `A_SpawnItemEx` and the four functions above
(`thingdef_codeptr.cpp`), `DThinker::TickThinkers` (`dthinker.cpp`), and `capture.cpp` for
`ActorTic`.

## Tests

- `computation/missilerun_compute_test.cpp`: the tics from each lag, held to a ping and to the
  setting; the player's, the planes' and the missile's tic in each; the wire's distance; the tics
  told; and the way out from the muzzle.
- `tools/fuactl/scenarios/netfadeshot.mjs`: missiles that end within those tics or just past them, by a
  wall or by themselves, with a first stay cut at random and a `NoDelay` first frame, each effect once.
- `tools/fuactl/scenarios/unlaggedmissile.mjs`: missiles of seven speeds at a strafing target, one
  hung from a ceiling and near and far marks, against what the shooter saw and what each client
  drew; ones the server destroys as they hit, with no Death or a zero-tic one's marker; and ones
  whose target steps onto their line once they have passed. Also with each frame cut in several
  datagrams and only a hit's own lost, and with whole snapshots lost while they fly.
