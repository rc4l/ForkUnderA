# features/warp

UZDoom's `P_Thing_Warp` (playsim/p_things.cpp) for ACS `Warp`: one function puts the caller beside its reference (or swaps
the two with `WARPF_MOVEPTR`), as UZDoom's ACS and DECORATE both call it.

- `computation/warp_compute.{h,cpp}`: the `WARPF` flags at UZDoom's numbers, the offset plan (a relative offset turned by
  the angle with its y to the right, the radius offset along the angle, the height offset onto z), the end angle, and the
  interpolation each flag picks: without `WARPF_INTERPOLATE` the caller's last-tic place is cleared, so it snaps.
- `warp.{h,cpp}`: `ThingWarp` on 48.16 positions. `WARPF_TOFLOOR` reads the floor under the new spot after the move links
  the caller there, also with `WARPF_ABSOLUTEPOSITION`. `WARPF_COPYPITCH`, `WARPF_COPYVELOCITY`, `WARPF_BOB`, the pitch
  offset and the closing `P_TryMove` are UZDoom's. A server sends what changed through net-replication's `SendMovedThing`.

## Hooks

- `p_acs.cpp`: `ACSF_Warp`, which fails first on a missing activator, reads its angle and pitch as ACS angles and arguments
  8 to 10 as the height, radius and pitch offsets, and enters a named state (exact or not) after a warp.
- `features/net-replication/actorstate.h`: `SendMovedThing`.
- `thingdef/thingdef_codeptr.cpp`: DECORATE's `A_Warp`, with UZDoom's height, radius and pitch offsets, its pointer a TID
  under `WARPF_USETID`, and its success state entered after a warp.

## Tests

- `computation/warp_compute_test.cpp`: offsets in each mode, the radius and height offsets, the angle and the interpolation.
- `fuactl scenarios acsolder`: Warp's relative, absolute-to-floor and radius offsets, its angle, the state jump and a null
  activator, against UZDoom's numbers.
