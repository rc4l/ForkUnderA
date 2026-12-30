# fine-chase

`A_fua_Chase(melee, missile, flags, turnspeed, speed, aimspeed, keepdistance)` looks for targets and attacks as `A_Chase`
does, and walks at any angle in place of the eight directions. The monster's facing is its heading, and turns by at most
`turnspeed` degrees a tic (12 by default). `melee` and `missile` left out are the monster's own states. For modders:
`docs/modding/decorate/A_fua_Chase.html`.

## How it walks

- **Where to:** straight at the target while the way there is open, else to the farthest point of the smart chase's
  way it can reach in a straight line (`features/smart-chase/computation/sightlines_compute.h`), so it cuts corners
  instead of following cells. It uses those maps without `+FUA_SMARTCHASE`. With `sv_fua_smartchase 0`,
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

`actor->movedir` stays the nearest of the eight directions, for saves, the wire and code that reads it. Where the
monster is headed (`AActor::FuaCourse`) is neither saved nor sent: it is worked out again on the next call.

## Cost

832 awake monsters in a hall of pillars took 0.85 ms of game time a tic, against 0.60 ms by `A_Chase` and 0.67 ms by
`A_Chase` with smart chase: about 0.3 microseconds more a monster. It sends nothing of its own; in
`tools/fuactl/scenarios/netfinechase.mjs` 72 walkers cost a client 9.6 kB/s against 8.4 kB/s.

## Hooks

- `p_enemy.cpp`: `A_DoChase`'s `gait`, and `A_fua_Chase`.
- `actor.h`: `FuaCourse`.
- `wadsrc/static/actors/actor.txt`, `constants.txt`: the function and its `CHF_FUA_` flags.
- `features/smart-chase/follow.h`: `LookUp`'s `anyAngle`, `WalkTo`.
- `features/decorate-blocks`: `A_fua_Chase` takes states and returns none.

`tools/fuactl/scenarios/finechase.mjs` judges each of these promises tic by tic, and `netfinechase.mjs` the walk on clients.
