# fine-chase

`A_fua_Chase(melee, missile, flags, turnspeed)` looks for targets and attacks as `A_Chase` does, and walks at any
angle in place of the eight directions. The monster's facing is its heading, and turns by at most `turnspeed`
degrees a tic (12 by default). `melee` and `missile` left out are the monster's own states.

## How it walks

- **Where to:** straight at the target while the way there is open, else to the farthest point of the smart chase's
  way it can reach in a straight line (`features/smart-chase/computation/sightlines_compute.h`), so it cuts corners
  instead of following cells. It uses those maps without `+FUA_SMARTCHASE`. With `sv_fua_smartchase 0`,
  `+FUA_NOSMARTCHASE` or a target the maps do not serve, it walks straight at the target and round what it meets.
- **Turning:** a monster turned well away from its way takes shorter steps, and past 120 degrees turns on the spot.
  Near a point it cannot turn to in time it slows down, so it does not circle it.
- **Wandering:** two slow waves of the monster's own sway its heading by up to 14 degrees, less within 256 units of
  where it goes and not at all in narrow gaps. `CHF_FUA_NOSWAY` turns that off.
- **Blocked:** it tries wider and wider headings on one side, then the other, and keeps to the side that worked for
  a few steps before easing back.
- **Attacks:** its move count runs as in `A_Chase`, so missile attacks are considered as often.

`actor->movedir` stays the nearest of the eight directions, for saves, the wire and code that reads it. Where the
monster is headed (`AActor::FuaCourse`) is neither saved nor sent: it is worked out again on the next call.

## Hooks

- `p_enemy.cpp`: `A_DoChase`'s `gait`, and `A_fua_Chase`.
- `actor.h`: `FuaCourse`.
- `wadsrc/static/actors/actor.txt`, `constants.txt`: the function and `CHF_FUA_NOSWAY`.
- `features/smart-chase/follow.h`: `LookUp`'s `anyAngle`, `WalkTo`.
