# features/acs-position

An actor's place and size set by handle (`features/acs-handles`), as ZScript's `SetOrigin` and `A_SetSize` set them.
Modder reference: [`docs/modding/acs/Actor_size_properties.html`](../../../../../docs/modding/acs/Actor_size_properties.html).

| Number | Function | Returns |
|---|---|---|
| 24036 | `fua_SetActorOrigin(h, x, y, z [, flags])` | 1; 0 for no actor, or with `FUA_ORIGIN_TESTFIT` where it doesn't fit |
| 24037 | `fua_SetActorSize(h, radius, height [, testpos])` | 1; 0 for no actor, or with `testpos` where it wouldn't fit, which undoes it |

- `fua_SetActorOrigin` moves the actor whatever is there, where `SetActorPosition` tests the fit and moves it back, and
  keeps its interpolation, so a script moving it a little each tic slides it smoothly; `FUA_ORIGIN_NOINTERP` snaps it
  (and the view, when it is the camera) instead (`ComputeOriginPlan`, `ComputeOriginResult`). A server sends the exact
  place (`netreplication::SendThingOrigin`, `MoveThingExact`); at snapshot level 2 the snapshot carries it instead. A
  client's snap reaches it as a slide of one tic, as other server moves do.
- `fua_SetActorSize` resizes as `A_SetSize` does, a negative dimension kept, through `actorresize::ResizeActor`, which
  `A_SetSize` and `SetActorProperty`'s `APROP_Radius` and `APROP_Height` share: it relinks the actor, keeps a pawn's
  standing height, and sends what changed (`netreplication::SendThingSize`, `SVC2_SETTHINGSIZE`, joiners included).
- A clientside script's move or resize stays on its machine.

## Hooks

- `p_acs.cpp`: the numbers in `EACSFunctions` and their cases in `CallFunction`; `APROP_Radius`/`APROP_Height` through
  `ResizeActor`.
- `thingdef/thingdef_codeptr.cpp`: `A_SetSize` through `ResizeActor`.
- `features/actorresize/actorresize.cpp`: `ResizeActor`.
- `features/net-replication/actorstate`: `SendThingOrigin`, `SendThingSize`.
- `features/acs-argcount`: each function's minimum argument count.
- `mcp_rpc.cpp`: `world.actors` lists each actor's radius and height.

## Tests

- `computation/acsposition_compute_test.cpp`: the flags and the answer.
- `fuactl scenarios acsposition`: a forced move into a wall, the fit test, a snap against a slide read from
  `world.actors`' previous place, a resize into a wall that `testpos` refuses, a kept dimension and a set one; it fails
  on a build without them.
- `fuactl scenarios netacsposition`: the server's move and resize on every client and a late joiner, and a player's own
  script putting its pawn somewhere; dropping `SVC2_SETTHINGSIZE` (`fua_debug_netdrop=232/70`) failed every client
  until the record's SIZE group carried the size to each mirror, which it does at every level.
  Its legacy config, the snapshot netcode off, keeps `SetThingSize` tested alone: with the
  client's `SetSize` call removed, it fails every client while lan and ping100 pass.
