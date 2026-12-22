# features/actor-refs

Actor references: a script names one actor by its handle negated, and that value goes wherever a TID
goes. Handles themselves live in [`features/acs-handles`](../acs-handles/README.md); every `fua_`
function that returns one now returns the reference (`acshandles::RefFor`), and every one that takes
one resolves either sign (`HandleTable::Resolve`). Modder reference:
[`Actor_handles.html`](../../../../../docs/modding/acs/Actor_handles.html).

- A TID argument at or below `kRefMax` (-2^30, `FUA_REF_MAX` to scripts) names its one actor, or none
  once it is gone (`ComputeIsRef`). `0` keeps meaning the activator where it did, and every other TID,
  negative ones included (ZDoom Wars gives its damage numbers TIDs below 0), is unchanged.
- No actor can be given a TID in the reference range: every place that gives one refuses it, gives `0`,
  and prints one console warning a map for that kind (`GivenTid`). Hexen-format maps store TIDs as
  16-bit signed numbers, so a map thing with a TID outside -32768..32767 loads with another.
- `fua_IsRef(value)` tells a reference from a TID: zt-bcc's `zcommon.h` makes it a macro comparing with
  `FUA_REF_MAX`, and ACC and a script that only imports `zcommon.bcs` call function 24146.
- `ActivatorRef()` is p-code 386 (`PCD_FUA_ACTIVATORREF`), written by zt-bcc; ACC calls the same
  thing as `fua_ActivatorRef`, 24145, which pays the function call.
- A reference resolves inline with no call (`HandleTable::Resolve`, `actor.h` includes the handle table
  for `FActorIterator`), and `FActorIterator::Next` keeps one test ahead of a positive TID's walk so MSVC inlines
  it where it did before. A ref costs what a TID does, within the few percent a rebuild of `p_acs.cpp`
  moves any ACS call by (timed per call under `perf.ticprof`, the spec's B1-B3).
- `FUA_NEWREF` (`INT_MIN`, `kNewRef`) as a spawn's newtid gives no TID and no warning, and a counting
  spawn (`Spawn`, `SpawnForced`, `SpawnSpot*`, `Thing_Spawn*`) returns the spawned actor's reference in
  place of the count, the last one's for several spots (`ComputeSpawnResult`).
- `fua_LastSpawned([i])` (24147) and `fua_LastSpawnedCount()` (24148) read what the script's last
  spawning call made, up to 64: those spawns, `SpawnProjectile`, `Thing_Projectile*`, `LineAttack`'s puff
  and `fua_SpawnIntercept`. The list (`SpawnList`) is the script's own, kept across a `Delay` and in
  saves (SAVEVER 4582), and cleared by its next spawning call (`SpawnScope`); it holds weak pointers, so
  no actor takes a handle until a script reads it.
- Online, a server spawn whose reference a script takes before its first tick (`FUA_NEWREF`, a
  `fua_LastSpawned` read) is promoted off the cosmetic route at its flush, as one with a TID is
  (`NoteSpawnRef`, reason 4 of `ComputeCosTidRule`), so later changes to it reach clients. A read after the
  flush is too late: a routed copy's server side may be gone, and the read gives 0.
- Parts 1 and 2 of DnD's actor-refs spec. The synced index and refs across machines come next
  (`.claude/notes/actor-refs-plan.md`, `.claude/notes/actor-refs-optionb.md`).

## In-engine hooks

| File | Hook |
|---|---|
| `actor.h` | `FActorIterator::Next`: an id at or below `kRefMax` yields the reference's actor, cycling with `NULL` as a TID's chain does; the handle table's declaration |
| `p_acs.cpp` | `SingleActorFromTID`; `PCD_FUA_ACTIVATORREF` (out of line, `ActivatorRefOf`, keeping the interpreter loop's code as it was); `fua_ActivatorRef`; `fua_IsRef`; `GivenTid` in `DoSpawn`, `LineAttack`'s puff and `PickActor`; `DLevelScript::FuaSpawnCall` around every spawning p-code and function, `FuaSpecial` for the line special p-codes, `NoteSpawned` in `DoSpawn` and for `LineAttack`'s puff, `fua_LastSpawned`, `fua_LastSpawnedCount`, the script's `fua_spawned` in `PropagateMark` and `Serialize` |
| `p_acs.h` | `DLevelScript::fua_spawned`, `FuaSpawnCall`, `FuaSpecial`, `PropagateMark` |
| `version.h` | SAVEVER 4582 |
| `features/net-snapshot/capture.cpp` | `NoteSpawnRef` marks a routed copy before its flush; the flush's reasons through `ComputeCosTidRule` |
| `features/net-snapshot/report.cpp` | the `[snap]` cosmetic line counts reasons 4 and 5 |
| `features/net-snapshot/ghostactor.cpp` | `ghost_TakeTID` takes a wire TID in the reference range as 0 (`ComputeGivenTid`) |
| `p_mobj.cpp` | `P_IsTIDUsed`; `GivenTid` for map things |
| `p_lnspec.cpp` | `GivenTid` in `Thing_ChangeTID`; `Thing_Hate`'s target check through `TidMatch` |
| `p_things.cpp` | `GivenTid` in `P_Thing_Spawn` and `P_Thing_Projectile`; `NoteSpawned` in `P_Thing_Spawn` and `P_Thing_LaunchProjectile` (`Thing_Projectile*`, `SpawnProjectile`, `fua_SpawnIntercept`) |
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
