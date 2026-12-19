# features/move-record

A monster's current melee or missile move, and a log of what its own states changed since the move
began, so a mod can interrupt the move and put those changes back. Asked for by DnD (pacify and
silence cutting a move); the spec is DnD's `.claude/specs/fua-monster-move-record.md`.

Opt-in: only a class with `+FUA_RECORDSTATEBITS` is recorded, and only on a server or offline.

- **Record:** opened when `A_DoChase` sends the monster to its melee or missile state, kept in a table
  by actor with `OF_FuaMoveRecord` on the actor, so `SetState` pays one bit test. A move that starts
  while one is open takes over its kind and tic and keeps its log.
- **End:** entering a state of its See, Spawn or Idle sequence (`ComputeRunLength`, `ComputeInSpan`),
  dying, being hidden or destroyed, or an interrupt. Not saved.
- **Log:** each of the monster's own actions in `SetState` is compared before and after
  (`ActionScope`) over the fields `ComputeFieldLoggable` names: the 14 flag words in net-snapshot's
  order, alpha, render style, gravity. A change notes the first original and the value the move left
  (`ComputeNoteChange`); bits put back drop out. The engine's chase bookkeeping bits are never logged.
  Changes made outside the monster's own actions (ACS, other actors) are never logged.
- **Restore:** `ComputeRestoredValue` puts back only bits still at the value the move left. Flag words,
  read in the snapshot's order (`netsnapshot::ReadFlagWords`), go back by `ComputeFlagWordSet`'s FlagSet
  through `actorflags::SetFlagWord` (relinking, map totals, the flag send); a test and `static_assert`s
  keep the two orders and network.h's FlagSet in step; alpha, render style and
  gravity are sent as `SetActorProperty` sends them. Floorclip follows `MF2_FLOORCLIP` back.

## ACS

| function | number | returns |
|---|---|---|
| `fua_GetActorMove(tid)` | 24142 | 0 for none, 1 melee, 2 missile |
| `fua_GetActorMoveTic(tid)` | 24143 | the move's start in `Timer()`'s tics, -1 for none |
| `fua_InterruptActorMove(tid [, str state = "See"])` | 24144 | how many moves it put back; `""` keeps the state |

Tid 0 is the activator. Costs on Sunder MAP11 with dnd.pk3 and every monster recorded: 6-7 µs a tic
on the firing lap, within run-to-run noise of the whole tic.

## Hooks

- `p_enemy.cpp` `A_DoChase`: `Start` before each of the two move `SetState` calls.
- `p_mobj.cpp` `AActor::SetState`: `NoteState` after a state is entered, `ActionScope` around the
  actor's own `CallAction`, `Forget` when it is hidden or destroyed by a NULL state.
- `p_mobj.cpp` `AActor::Destroy` and `p_interaction.cpp` `AActor::Die`: `Forget`.
- `p_acs.cpp`: the three functions; `ScriptSetActorState` is `SetActorState`'s change, shared.
- `actor.h` / `thingdef_data.cpp`: `FUAF_RECORDSTATEBITS`; `dobject.h`: `OF_FuaMoveRecord`;
  `info.h`: `FActorInfo::FuaMoveSpans`.

## Tests

- `computation/moverecord_compute_test.cpp`.
- `tools/fuactl/scenarios/moverecord.mjs`: offline and on a snapshot server with a client.
