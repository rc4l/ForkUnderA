# features/actor-motion

`fua_GetActorMotion`, an actor's motion as one vector: its velocity plus the walking steps a
monster takes by position, which `GetActorVelX/Y/Z` never show (a walker's velocity stays 0).
zt-bcc's `ActorMotion(tid)` compiles to it with `-target fua`. Modder reference:
[`docs/modding/acs/fua_GetActorMotion.html`](../../../../../docs/modding/acs/fua_GetActorMotion.html).

```
fua_GetActorMotion(int tid [, int channel])                   24015
```

- Returns the motion's x and writes its y and z to cells 0 and 1 of the map array in map variable
  `channel`, as `fua_Vec` does (`zx::acsvec::WriteChannel`); no channel writes nothing. Tid 0 is
  the activator; no actor gives 0.
- A step is what one `P_Move` call moved the walker (`StepGuard`), whichever way it returned, so a
  step down stairs carries its height and a refused move counts as a step of 0. Its interval is the
  tics since the step before it, or the frame's tics after none or a gap over 35 tics. The step's
  share counts on the tic it was taken and for the rest of its interval, then reads 0 until the next
  one, since scripts tick after actors: a script reading every tic sums to the walk.
- A move longer than the walker's speed on either axis is a teleport a line crossed into, and drops
  the step (`ComputeStepIsWalk`).
- Each axis is rounded half away from zero and saturated to 32 bits (`ComputeMotion`).
- Steps are kept in a table by actor, only for walkers that have moved, and are not saved: after a
  load a walker reads its velocity until it steps again.
- Netplay: the server and offline game record steps; a legacy client's copy walks the server's
  directions with `P_Move` too, so its scripts read the same. A snapshot mirror moves by records
  rather than steps, so on a snapshot client a walker reads its velocity alone.

## Hooks

- `p_enemy.cpp` `P_Move`: a `StepGuard` made once the step's speed is known.
- `p_mobj.cpp` `AActor::Destroy`: `Forget`.
- `p_acs.cpp`: `ACSF_fua_GetActorMotion` in the function list, pinned by a `static_assert`, and its
  `CallFunction` case.
- `features/acs-argcount`: its one needed argument.
- `features/acs-intercept`: the solve leads its target by `Motion`.

## Tests

- `computation/actormotion_compute_test.cpp`.
- `fuactl scenarios actormotion`: a wandering monster's motion sampled every tic against its walk,
  a gliding thing's against its velocity, and a held walker reading 0; offline, on a snapshot
  server, and on the legacy netcode's server and clients.
