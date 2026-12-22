# features/actor-refs

Actor references: a script names one actor by its handle negated, and that value goes wherever a TID
goes. Handles themselves live in [`features/acs-handles`](../acs-handles/README.md); every `fua_`
function that returns one now returns the reference (`acshandles::RefFor`), and every one that takes
one accepts either sign (`ComputeHandleOfValue`). Modder reference:
[`Actor_handles.html`](../../../../../docs/modding/acs/Actor_handles.html).

- A negative TID argument names its one actor, or none once it is gone. `0` keeps meaning the activator
  where it did, and positive TIDs are unchanged.
- No actor can be given a negative TID: every place that gives one refuses it, gives `0`, and prints
  one console warning a map for that kind (`GivenTid`). Hexen-format maps store TIDs as 16-bit signed
  numbers, so a map thing with a TID over 32767 loads with none.
- `ActivatorRef()` is p-code 386 (`PCD_FUA_ACTIVATORREF`), written by zt-bcc; ACC calls the same
  thing as `fua_ActivatorRef`, 24145, which pays the function call.
- A reference resolves inline with no call (`HandleTable::Resolve`, `actor.h` includes the handle table
  for `FActorIterator`), and `FActorIterator::Next` keeps one test ahead of the TID walk so MSVC inlines
  it where it did before. A ref costs what a TID does, within the few percent a rebuild of `p_acs.cpp`
  moves any ACS call by (timed per call under `perf.ticprof`, the spec's B1-B3).
- Part 1 of DnD's actor-refs spec; no netcode. Refs across machines, `FUA_NEWREF` and the synced
  index come later (`.claude/notes/actor-refs-plan.md`).

## In-engine hooks

| File | Hook |
|---|---|
| `actor.h` | `FActorIterator::Next`: a negative id yields the reference's actor, cycling with `NULL` as a TID's chain does; the handle table's declaration |
| `p_acs.cpp` | `SingleActorFromTID`; `PCD_FUA_ACTIVATORREF` (out of line, `ActivatorRefOf`, keeping the interpreter loop's code as it was); `fua_ActivatorRef`; `GivenTid` in `DoSpawn`, `LineAttack`'s puff and `PickActor` |
| `p_mobj.cpp` | `P_IsTIDUsed`; `GivenTid` for map things |
| `p_lnspec.cpp` | `GivenTid` in `Thing_ChangeTID`; `Thing_Hate`'s target check through `TidMatch` |
| `p_things.cpp` | `GivenTid` in `P_Thing_Spawn` and `P_Thing_Projectile` |
| `thingdef/thingdef_codeptr.cpp` | `GivenTid` in `A_SpawnItemEx` |
| `features/decorate-methods/actorchanges.cpp` | `GivenTid` in the `ChangeTid` method, where it runs |
| `features/acs-intercept/acsintercept.cpp` | `GivenTid` in `fua_SpawnIntercept` |
| `d_net.cpp`, `cl_main.cpp` | `GivenTid` for `summon` and `SetThingTID` |
| `p_enemy.cpp` | `LookForTIDInBlock` resolves `TIDtoHate` once a block (`TidMatch`) |
| `p_interaction.cpp`, `p_map.cpp` | the `TIDtoHate` tests through `Hates` |
| `p_teleport.cpp` | `EV_TeleportSector`'s group through `TidMatch` |
| `features/acs-queries/acsqueries.cpp` | `FQ_TID` resolves a reference once a query |
| `features/effects/effects.cpp` | an effect holding a handle stays an actor, as one with a TID does |
| `features/view-fog/viewfog.cpp` | a server refuses a reference as the fog's centre, which clients would resolve against their own handles (`ComputeFogRefRefused`) |
| `g_level.cpp` | `NewLevel` before `P_SetupLevel` |
