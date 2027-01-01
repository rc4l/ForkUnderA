# features/smooth-steps

Monsters walk in whole steps: one chase call every few tics moves them their `Speed`, which is drawn as a slide over one
tic and then standing still. Here a step is drawn over all the tics to the next one, so a walk is one even motion.

- `cl_fua_smoothsteps`: 0 no monster, 1 (default) those with `+FUA_SMOOTHSTEPS`, 2 all but `+FUA_NOSMOOTHSTEPS`. ACS
  `SetActorFlag` changes either flag for one monster, from its next step on.
- What is warped to a gliding monster is drawn beside it, whatever its own flags.

- Drawing only. The monster stands where it always did for shots, collision, scripts and saves; it is drawn up to one
  step behind that.
- `computation/stepglide_compute`: `ComputeStepGlide` (a step's glide, going on from where the last one has the monster
  drawn), `ComputeGlideOffsets` (how far from the monster it is drawn as a tic begins and ends) and `ComputeGlideTics`.
- A step lasts as many tics as the state it was taken in, times the steps it stands for (`features/chase-trim`'s double
  steps of far monsters), 16 at most.
- A turn made in a chase call or by `A_Face` is drawn over its state's tics too, 8 at most (`TurnWatch`, `ComputeTurnGlide`),
  so `A_FaceTarget(25)` in an attack swings round instead of jumping. The record is marked `RF_INTERPOLATEANGLES` meanwhile.
- A walker of `A_fua_Chase` (`features/fine-chase`) needs no flag at 1.
- `nomonsterinterpolation` wins over it, and a server keeps nothing.
- A netgame's monsters are mirrors, which take no steps of their own: there `fua_csnap_smooth_entities 2`
  draws steps so, but no turns, as a mirror's angle is smoothed at no setting.

- `fua_copy_monsters` (`features/gamecopy`, diagnostic builds) prints where each monster stands and where the copied tic
  draws it; `tools/fuactl/scenarios/smoothsteps.mjs` judges by it.

## In-engine hooks

- `actor.h` `FUAF_SMOOTHSTEPS`, `FUAF_NOSMOOTHSTEPS`; `thingdef/thingdef_data.cpp`: their DECORATE names.
- `actor.h` `AActor::FuaStep`, `FuaTurn`: the glides, unsaved.
- `p_enemy.cpp` `A_DoChase`, `A_Face`: `TurnWatch`.
- `p_enemy.cpp` `P_Move`: `Stepped`, once a step is taken where it was tried (not over a teleport line or on ice).
- `p_map.cpp` `P_TeleportMove`, `p_things.cpp` `P_MoveThing`, `features/acs-position` `SetActorOrigin` (when it snaps):
  `Forget`.
- `features/warp/warp.cpp`: `Follow`, so what is warped to a monster is drawn beside it.
- `features/gamecopy/gamecopy.cpp` `TakeActor`: `Place` and `PlaceTurn`, once a tic, so frames do no more work than before.
