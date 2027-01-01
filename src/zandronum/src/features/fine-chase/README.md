# fine-chase

`A_fua_Chase(melee, missile, flags, turnspeed, speed, aimspeed, keepdistance)` looks for targets and attacks as `A_Chase`
does, and walks at any angle in place of the eight directions. The monster's facing is its heading, and turns by at most
`turnspeed` degrees a tic (12 by default). `melee` and `missile` left out are the monster's own states. For modders:
`docs/modding/decorate/A_fua_Chase.html`.

## How it walks

- **Where to:** straight at the target while the way there is open, else to the farthest point of the smart chase's
  way it can reach in a straight line (`features/smart-chase/computation/sightlines_compute.h`), so it cuts corners
  instead of following cells. With `CHF_FUA_CUTCORNERS` it compares all ways of the same length (`ComputeFarthestOfAll`), as
  the first of them may run into the wall short of a corner. It uses those maps without `+FUA_SMARTCHASE`. With `sv_fua_smartchase 0`,
  `+FUA_NOSMARTCHASE` or a target the maps do not serve, it walks straight at the target and round what it meets.
- **Turning:** a monster turned well away from its way takes shorter steps, and past 120 degrees turns on the spot.
  Near a point it cannot turn to in time it slows down, so it does not circle it.
- **Wandering:** two slow waves of the monster's own sway its heading by up to 14 degrees, less within 256 units of
  where it goes and not at all in narrow gaps. `CHF_FUA_NOSWAY` turns that off.
- **Blocked:** by a wall it slides along it, one axis at a time (`ComputeSlides`), which also lines it up with a
  doorway. By anything else it tries wider and wider headings on one side, then the other. It keeps its side until it
  has walked freely for a while (`ComputePicksSide`), and among other monsters it seldom steps back (`ComputeTries`).
- **Jammed:** one refused every heading three times among other monsters follows the smart chase's right of way for 16
  to 31 calls (`ComputeJamCalls`), its body kept towards where it is going. A crowd at a corner would else stand for good.
- **Attacks:** its move count runs as in `A_Chase`, so missile attacks are considered as often.
- **Lining up:** once a missile attack is due it stands and turns by up to `aimspeed` a tic, and fires when the rest of the
  turn fits in one step (`TakeAim`). It gives up when it loses sight of its target or a still one would long be faced
  (`ComputeAimCalls`). `CHF_FUA_NOAIMTURN` fires at once.
- **`speed`:** what it walks in this call in place of its `Speed`, which is back once the step is taken.
- **In plain view** (`Dance`): `CHF_FUA_SIDESTEP` walks off the line to the target for a stretch at a time (`ComputeLeg`),
  and `keepdistance` backs away from one it sees too near for at least 30 tics (`ComputeBacks`), whether or not it could walk
  straight to it. It faces the target in both.
- **Starting:** once each time it wakes it goes on to a random later frame of its walk (`StartsElsewhere`), past nothing but
  frames that call this same function. `CHF_FUA_NOSTAGGER` turns that off.
- **Drawing:** its steps and turns are drawn evenly without a flag (`features/smooth-steps`).

## Imperfect tracking and groups (`roam.cpp`)

`fua_TrackingError least[, most]` gives each monster a share of its own, kept for life. Only while its target is out of
sight does it make mistakes; one that sees its target walks as any other.

- **A wrong turn** (`ComputeAstray`): it sets out for a cell off the shortest way, walks there, looks round and goes on
  from where it is. A wrong turn starts only nearer to the target than the last one did, by at least what that one cost, and
  never near a place it took one to before, so it always arrives.
- **A vague aim** (`ComputeRough`): it heads for a place near the target instead of the target, nearer the closer it is.
- **A look round** (`Pauses`): it stands and turns to both sides, for `fua_LookAroundTics` or by its error.

`+FUA_FLANKS` sends half of a group by another way of similar length that joins the shortest one further on
(`ComputeByways`, `ComputeRejoins`), and lets each come in from its own side once it walks straight at the target
(`ComputeLean`). One search goes over at most 1500 cells, and after 3000 in a tic the others wait for another.

## Dodging (`dodge.cpp`)

`fua_DodgeChance least[, most]`: a missile of a player or of its target that is about to pass within 12 units of it is
rolled for once, when it is fired. One it means to dodge it steps aside from in time at one and a half times its Speed,
to the side it has less far to go. It thinks of dodging at most once in 18 tics, and never dodges hitscan.

## Flying (`fly.cpp`)

A floating monster of `A_fua_Chase` is moved up and down by `Soar` in place of the engine's floating: it gathers speed
and slows down over several tics, and climbs no faster than it has to for its height to be right when it gets there
(`ComputeClimbMost`): at least at three quarters of its `FloatSpeed`, at most at one and a half times, three times that in a dive.

- **Edges:** it looks 288 units ahead, by the straight line it flies or along its mapped way (`LookAlong`), and is over a
  floor before it is there.
- **`fua_CruiseHeight`:** it flies that far over its target and dives at it from mid range, then climbs back and flies
  off by the first open way (`PeelsOff`) until it is far enough for the next dive.
- **`fua_BankAngle`:** it gathers a turn over some tics, keeps flying through it and eases out of it (`ComputeSpin`), and is drawn
  leaning into it, fully at six degrees a tic. It always flies as by `CHF_FUA_CUTCORNERS`, and goes on
  with the rest of its step past a point it reaches (`FlyOn`). Only the copy that is drawn leans
  (`LeanDrawn`), a sprite as by `+ANGLEDROLL` but keeping its height and never taken
  for one seen from behind; the actor's own roll stays as it is. The turn is measured from the way it was last drawn
  facing (`FuaBank`), as `PrevAngle` equals `angle` on a client's mirror.

`actor->movedir` stays the nearest of the eight directions, for saves, the wire and code that reads it. Where the
monster is headed (`AActor::FuaCourse`) is neither saved nor sent: it is worked out again on the next call.

## Cost

832 awake monsters in a hall of pillars took 0.86 ms of game time a tic, against 0.60 ms by `A_Chase` and 0.67 ms by
`A_Chase` with smart chase: about 0.3 microseconds more a monster. `CHF_FUA_CUTCORNERS` makes it 0.90 ms. It sends nothing of its own; in
`tools/fuactl/scenarios/netfinechase.mjs` 72 walkers cost a client 9.6 kB/s against 8.4 kB/s.

## Hooks

- `p_enemy.cpp`: `A_DoChase`'s `gait`, and `A_fua_Chase`.
- `actor.h`: `FuaCourse`, `FuaBank`, `FUAF_FLANKS` and the `AMETA_Fua` numbers of the properties; `features/actor-layout/classfields.h`: `FuaBankAngle`.
- `thingdef/thingdef_properties.cpp`, `thingdef_data.cpp`: the properties and the flag.
- `p_mobj.cpp`: `ShotFired` at the end of `P_CheckMissileSpawn`, `Soar` before the engine's floating in `P_ZMovement`, and the
  memories of a destroyed actor dropped. `p_setup.cpp`: `ForgetLevel` drops all of them with the level.
- `features/gamecopy`: `LeanDrawn`.
- `features/net-replication`: `SendSoared`.
- `wadsrc/static/actors/actor.txt`, `constants.txt`: the function and its `CHF_FUA_` flags.
- `features/smart-chase/follow.h`: `LookUp`'s `anyAngle`, `WalkTo`.
- `features/decorate-blocks`: `A_fua_Chase` takes states and returns none.

`tools/fuactl/scenarios/finechase.mjs` judges each promise of the walk tic by tic, `roamchase.mjs` tracking and groups, `sensechase.mjs` dodging and flying, `leanview.mjs` that a lean keeps the side a sprite shows, `netfinechase.mjs` the walk on clients, and `netsensechase.mjs` flyers and dodgers there.
