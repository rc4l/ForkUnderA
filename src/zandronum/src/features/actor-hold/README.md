# features/actor-hold

An actor held still for a while: its state clock stands, its physics and hits go on, and it may wear the
picture of another state meanwhile. Asked for by DnD (stuns). For modders:
`docs/modding/acs/Holding_actors.html`.

| function | number | returns |
|---|---|---|
| `fua_HoldActor(ref, tics [, pose])` | 24223 | 1 when it took effect |
| `fua_GetActorHold(ref)` | 24224 | tics left, -1 until released, 0 not held |
| `fua_GetStateSprite(ref, state)` | 24225 | the sprite a pose of that state shows, `"####"` for none |
| `fua_GetStateFrame(ref, state)` | 24226 | its frame letter, `"#"` for none |

- **Held:** `FUAF_HELD` in `fua_flags`, set here alone and named by no flag table; the tics left, the pose and
  what the actor is owed live in `Ext().FuaHold` (`HoldRun`), so an unheld actor pays one bit test a tic.
- **Count:** `SkipsClock` skips a step per tic left and ends the hold on the first step past them, which runs, so
  a pose shows for the whole hold. Between the two, `fua_GetActorHold` already reads 0.
- **Pose:** a picture only (`ComputePoseLook`), set as `A_CopySpriteFrame` sets one. The actor's own is kept
  and put back (`ComputeReleasedLook`), unless a script moved it to another state.
- **Owed See:** a sleeping monster hit while held, and a charging one, whose charge the hold ends, go to
  See when released, unless a script moved them on.
- **Ends early**, without that: death, a missile's explosion or last bounce (`P_ExplodeMissile`, the Heretic
  bounces), a morph, being hidden, an item being picked up.

## Online

Snapshot level 3 only (`fua_snap_nolegacy 3`, the default): below it a mirror takes no flag words, so it runs on.

The server decides; a client's call on its actor returns 0. The flag crosses in the snapshot's FLAGS group and
the pose as a told sprite, so nothing is added to the wire. A client runs states on by itself, so:

- the server tells each client the state again as a hold begins and ends (`HoldEdgeOf`, a count of both, and
  `ComputeHoldOwesState`, against the count that client was last told at) and never withholds a state change while one lasts; a state's age leaves out its
  held tics (`NoteHeldTic`, `ComputeUnheldAge`);
- a held mirror stands on the record's tics (`ghost_HoldStep`), unless it was told dead after its flags
  (`GhostHeld`), and once released walks on from them to the
  mirrors' own clock (`ComputeReleasedRun`), which may lead the newest record by a few tics, so it goes on in
  step with the mirrors never held.

## Hooks

- `p_mobj.cpp`: `AActor::Tick` before the state clock, `P_ZMovement`'s float, `SetState` on a hidden actor,
  `P_ExplodeMissile`, `FloorBounceMissile`, `AActor::Serialize`. `p_map.cpp`: `P_BounceActor`.
  `g_shared/a_pickups.cpp`: `AInventory::GoAway`. `g_shared/a_fastprojectile.cpp`: its own state clock.
- `p_interaction.cpp`: `Die`, the four pain and wound entries, `WakeByHit`. `p_lnspec.cpp`:
  `Teleport_ZombieChanger`'s pain. `g_shared/a_morph.cpp`: `P_MorphMonster`.
- `g_doom/a_scriptedmarine.cpp` `Tick`, `SetSprite`: the marine's own sprite over its pose's (`WearSprite`).
- `features/smart-chase/crowd.cpp` `OnRoute`: a held walker is a blocker that will not move on.
- `features/move-record`: the flag is never logged, so an interrupt leaves a hold alone.
- `features/net-snapshot`: `capture.cpp`, `clienttrack.cpp`, `entities.cpp`, `ghostactor.cpp`.
- `actor.h`, `version.h` (save version 4585), `p_acs.cpp`, `features/acs-argcount`.

## Tests

- `computation/hold_compute_test.cpp`, and `net-snapshot/computation/heldactor_compute_test.cpp` for the online side.
- `tools/fuactl/scenarios/actorhold.mjs` alone and `netactorhold.mjs` on a snapshot server, both on
  `fixtures/actorhold/holdt.bcs`.
