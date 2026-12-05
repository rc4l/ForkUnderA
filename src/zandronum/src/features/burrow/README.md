# Burrowing missiles

A missile with `+CANBURROW` (or one of its four surface flags) that hits a wall, floor, ceiling or solid 3D floor
can go into it and come out the far side, instead of exploding or bouncing. Modder reference:
[`docs/modding/decorate/Burrowing.md`](../../../../../docs/modding/decorate/Burrowing.md).

- **The path is fixed at the impact.** The missile follows its flight line, or with `+BURROWGRAVITY` the arc it
  would have flown, `ComputeFlightPos` stepping it as `P_ZMovement` does (a tic moves by `velz`, then gravity). The
  exit is known before it goes in, so a burrow costs one trace and, online, one message.
- **The trace.** `BuildCells` walks `FPathTraverse` (lines only) along the path seen from above and records one
  cell per sector crossed: its planes, its solid 3D floors, and whether the line was crossed into its back with no
  sector there, which is outside the map. A point behind a wall still maps to a subsector, so outside-ness comes
  from the crossings, never from where a point lies.
- **The decision** (`ComputeBurrowPath`) tests the box's column at its centre, so a step lower than half the box
  still stops it: the entry is the first face its column meets (it must touch within `TOUCH_TICS` of the impact,
  or what stopped it was something else), the exit is the first place past a face where the whole box fits again,
  and too-narrow gaps are passed by. A line blocking projectiles or everything, a horizon, a polyobject's line, a
  sky plane, or a line into the space over a sky ceiling or under a sky floor is burrow-proof.
- **The timeline** (`ComputeBurrowSchedule`): `BurrowEnterTime` tics to sink wholly in, flight speed across,
  `BurrowExitTime` tics to come wholly out; a time of 0 is flight speed. A wall thinner than the box meets halfway.
- **The run** lives in the rare-field block (`ZxActorExt::BurrowRun`), so only a burrowing missile owns one.
  While it runs, `AActor::Tick` and `AFastProjectile::Tick` skip their movers and `zx::burrow::Tick` places the
  missile on its path with `SetOrigin`: no line clipping, specials or gravity of its own.
- **Hits.** Sinking in and coming out, part of it is in the open: each tic runs `P_CheckPosition`'s things-only
  walk, so `PIT_CheckThing` damages, rips or blocks as for a flying missile; a block puts the missile back where it
  was last clear and explodes it there. A reflective actor explodes it rather than turning it.
- **The way out is checked again** as it starts out. A door or lift that closed it re-walks the same path from
  where the missile is (`Request::startU`), on to the next way out, or it dies there.
- **States.** `Burrow` (with `.Wall`, `.Floor`, `.Ceiling` for the face's side) on going in, `Burrow.Exit` (same
  sub-labels, never the bare `Burrow`) on starting out, `Burrow.DeadEnd` (else `Death`) when it dies inside. Without
  a `Burrow.Exit`, a missile a `Burrow` state took returns to `Spawn` when it is out.

## Files

- `computation/burrow_compute.{h,cpp}`: the pure rules, 100% covered by `burrow_compute_test.cpp`.
- `burrow.{h,cpp}`: the trace, the run's tics, its end, and its savegame.

## In-engine hooks

- `actor.h`: the `FUAF_CANBURROW*`, `FUAF_BURROWDEADENDS` and `FUAF_BURROWGRAVITY` bits, and the burrow fields in
  `ZxActorExt`.
- `thingdef/thingdef_data.cpp`, `thingdef_properties.cpp`, `thingdef_expression.cpp`,
  `wadsrc/static/actors/actor.txt`: the flags, the four properties and the natives.
- `namedef.h`: `Burrow` and `DeadEnd`, appended.
- `p_mobj.cpp`: `AActor::Tick` (the run in place of the movers), `P_XYMovement`'s wall branch, `P_ZMovement`'s
  floor and ceiling hits, `P_CheckMissileSpawn` (fired point-blank into a wall), `P_ExplodeMissile`
  (`EndForExplosion`), and `AActor::Serialize`.
- `g_shared/a_fastprojectile.cpp`: the run in place of the sub-steps, and the three explode sites.
- `version.h`: SAVEVER 4569.
- `tools/data/flag-bits-snapshot.txt`: the new bits.

## Known limits

- With `r_spriteclip 2` or `3` the GL renderer lifts a burrowing missile's sprite out of a floor it sinks into.
  At the default 1 only living things are lifted, so a missile is drawn where it is.
- A bouncer touching an actor while half in a wall explodes; it does not bounce off it.

## Tests

- `computation/burrow_compute_test.cpp`.
- `fuactl scenarios burrow`: a 64-thick one-sided wall passed, a 192-thick one refused at the face, a floor
  refused to a walls-only drill, a raised block entered by its top and left by its side (and refused to a
  floors-only drill), a solid 3D floor passed upward (and refused with `-CANBURROW3DFLOORS`), 20 tics in and 3
  out timed, a dead end dug into, a burrow-proof wall refused and then opened by `Line_SetBlocking`, a monster at
  the far face struck (and ripped by a ripper), two gravity arcs leaving at their own heights, a bouncer that
  burrows once and then bounces, `BurrowCount 1`, and a door shut while a drill is inside.
