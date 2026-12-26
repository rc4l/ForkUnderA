# What an actor stands on (P_TestMobjZ)

UZDoom's rework of `P_TestMobjZ` (uzdoom@878c5f0857): the function that finds the thing an actor rises into or
lands on now checks in `PIT_CheckThing`'s order and holds a missile to the same rules, so a missile moving up
or down passes what it would pass moving sideways:

- a `+NONSHOOTABLE` thing, a ghost to a `+THRUGHOST` missile, its shooter's species under `+MTHRUSPECIES`,
  its shooter (unless `+HITOWNER`), a teammate under `ZADF_SHOOT_THROUGH_ALLIES`, a `+THRUREFLECT` reflector,
  and a thing it rips;
- a thing below its clip height, where a negative `ProjectilePassHeight` counts under `compat_missileclip`
  or `sv_autocompat` (features/autocompat), or above one counted down from a reversed player's feet
  (features/reverse-gravity).

A non-solid MBF bouncer is held to the same rules, and no actor stands on a `+TOUCHY` thing.

Only an actor that can pass over others (`+CANPASS`) asks `P_TestMobjZ`, so most missiles never reach it.
UZDoom's `CanCollideWith` check is left out: it calls a ZScript virtual that returns true unless a ZScript
class overrides it, and no mod this engine loads can, so leaving it out changes nothing. Strife's `+SPECTRAL` check is
left out too, as our `PIT_CheckThing` has none.

## Computation

- `computation/testmobjz_compute`: a projectile's clip height against a thing (shared with `PIT_CheckThing`),
  and whether a missile passes a thing.

## In-engine hooks

- `p_map.cpp` `P_TestMobjZ`: the reordered checks and `ComputeMissilePassesThing`.
- `p_map.cpp` `PIT_CheckThing`: `ComputeProjectileClipHeight`.

## Tests

- Unit: `computation/testmobjz_compute_test.cpp`.
- Engine: `tools/fuactl/scenarios/testmobjz.mjs` drops a `+CANPASS` missile onto a solid post and onto a
  `+NONSHOOTABLE` one; `--uzdoom` runs the same map in UZDoom.
