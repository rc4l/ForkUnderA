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
- `FUA_TEMPREF` (-2146959360, `kTempRef`, whose slot bits are 0 so it names no actor) does the same with a reference that ends
  at the actor's first tick (`TempRefFor`, `HandleTable::Acquire`'s `temporary`): use it for anything set up once and left alone.
  The effect pool ignores a temporary slot (`HoldsLastingRef`) and adopts the actor, whose `Destroy` releases it; any other
  actor's is released in `TickThinkers` (`acshandles::AtFirstTick`). `HandleFor` and an index make it last (`KeepRef`), so data,
  `RefFor`'s every caller and `fua_SetActorIndex` do; `NoteSpawnRef` runs then and not at the spawn, so an effect the server
  spawns stays on the cosmetic route, whose event carries no pitch, roll or flags. A temporary slot is saved as a lasting one.
- `fua_LastSpawned([i])` (24147) and `fua_LastSpawnedCount()` (24148) read what the script's last
  spawning call made, up to 64: those spawns, `SpawnProjectile`, `Thing_Projectile*`, `LineAttack`'s puff
  and `fua_SpawnIntercept`. The list (`SpawnList`) is the script's own, kept across a `Delay` and in
  saves (SAVEVER 4582), and cleared by its next spawning call (`SpawnScope`); it holds weak pointers, so
  no actor takes a handle until a script reads it. A missile that bursts as it spawns is listed, since its
  actor lives on through its death states; a spawn the engine removed at once is not.
- Online, a server spawn whose reference a script takes before its first tick (`FUA_NEWREF`, a
  `fua_LastSpawned` read) is promoted off the cosmetic route at its flush, as one with a TID is
  (`NoteSpawnRef`, reason 4 of `ComputeCosTidRule`), so later changes to it reach clients. A read after the
  flush is too late: a routed copy's server side may be gone, and the read gives 0. A ref sent before the
  flush, by `fua_NamedExecuteRefs` or a `fua_RefNetID` read, gives the copy its NetID then, with the flush's
  exemptions (`TakeRefNetID`), so the ref reaches clients in the copy's spawn tic. Only level 3 waits for its
  snapshot enter; below it the call runs on arrival, and the ref may read 0 (decided 2026-12-24).
- The actor index (`AActor::fua_index`, `actorindex.cpp`): one number per actor, 1 to 2^20 - 1, that the
  TID leaves free for the map. `fua_SetActorIndex(ref, n)` (24154) gives it and takes it from its holder,
  0 clears; one out of range is refused with one warning a map (`ComputeIndexSet`). `ActorIndex(ref)` is
  p-code 387 (`PCD_FUA_ACTORINDEX`; a ref resolves inline and call-free in `ActorIndexOfTid`, a TID out of line), and ACC calls it as
  `fua_ActorIndex` (24155); `fua_ActorByIndex(n)` (24156) gives the holder's reference. `FQ_INDEX, lo, hi`
  keeps actors whose index lies in `lo..hi`, `lo` alone when `hi` is left out (`ComputeIndexInRange`), in
  queries and trace rules alike.
- The index lives in the actor: it is saved (SAVEVER 4582), kept on a hub map with the actor, travels with
  the player, and goes free when the actor is destroyed. Each machine's index to holder table
  (`IndexTable`) is rebuilt from the actors at every level's start, after travel (`RebuildIndex`).
- A client indexes only its own client-side actors; the server's come with the server's index (refused,
  one warning a map).
- Online the index rides the snapshot's FUAINDEX group (wire v50) at every level: a client gives it to its own actor for
  the id, another player's pawn among them, and to the mirror when it has none, as for every other actor at level 3, so it
  is on the actor a reference names (`Holder`), and the server's index wins over a local holder
  (`TakeServerIndex`, which actor-refs installs as net-snapshot's `SetMirrorIndex` hook, and `ComputeIndexOnMirror`). A routed cosmetic copy indexed before its flush takes a
  NetID for it (reason 5).
- Refs across machines (`netrefs.cpp`): a net ref is opaque to scripts, since the netcode's Phase 7 may widen net
  ids past 16 bits. Today it is an actor's net id in bits 0-15, its id's generation in 16-23 and a mark in bit 24,
  so generation 0 is still checked (`ComputeNetRefValue`). `fua_RefNetID(ref)`
  (24158) gives it; `fua_NetIDRef(v)` (24159) gives this machine's ref for one, or for a bare `GetNetID`
  number with no generation to check, by the stand-in rule a script's activator follows, and never waits.
- `fua_NamedExecuteRefs(script, refmask, a1..a4)` (24157) starts the script as `ACS_NamedExecuteAlways`
  does. A CLIENTSIDE script on a server goes as `FuaACSScriptExecuteRefs` with each `refmask` argument that is
  a ref sent as its net id and generation in two variable-length fields (`ComputeSentArgField`), the mask as
  four bits, the line plus one so no line costs two bits, and no map number (always this map): a call with
  three refs to low ids is 12 bytes against `ACSScriptExecute`'s 24. Any other start passes the arguments
  unchanged. Below level 3, or when every ref's actor is under a second old (its enter may be in flight), one
  command goes to every client; otherwise each client is sent a ref only for an actor it holds or whose enter is in its unacked
  frames (`ComputeNetRefNeedsCheck`, `ComputeNetRefSent`, `Believes`, `EnterInFlight`), a player, the client's own
  or the one a spectator views, never being checked, and clients sent the same arguments share one built
  command (`ComputeSentGroup`), so the server's send stays at a broadcast's cost (spec B7). A client turns each into
  its own ref, waiting up to the early call bounds for a mirror yet to enter (`DeferUntilReady`,
  `ComputeNetRefFate`), a call with no activator too; one that runs out runs with its activator and 0 for each
  ref still missing.
- A player's reserved net id keeps generation 0 in the id list, so its net refs carry the server's count of
  the player's bodies instead (`NoteNewBody` in `P_TakeReservedNetID`), sent as `FuaPlayerBody` beside every
  `SpawnPlayer`, a joiner's included: a net ref to the body before a respawn names nothing after it.
- `fua_SetPointer(ref, aaptr, target [, ptrflags])` (24160) is `SetPointer` on any actor, the activator left alone. A target
  of 0 is no actor, never the activator, so an empty reference clears the pointer (`ComputePointerChange`), and a monster
  given a player as its master goes through `APROP_MasterTID`'s `DoSetMaster` first, which sets its side. It sends nothing of
  its own: a server's change reaches clients through what the snapshot already carries, and at level 2 the side's
  flag through net-replication's `StateChangeScope`.
- `fua_tids [lo [hi]]` (`tidreport.cpp`, diagnostics builds) lists the TIDs in use on this machine: each range (freed gaps up to
  64 joined) with its holders' classes and how many the map placed (`SavedTID`), then each TID one of those shares with an actor
  given it later (`ComputeTidReport`). An actor a spawner put in a map thing's place counts as given later. A client knows no
  actor as the map's, so run it in single player or on the server.
- DnD's actor-refs spec, Parts 1 to 4, N1, N2 and N6 (`.claude/notes/actor-refs-plan.md`, `.claude/notes/actor-refs-optionb.md`).

## In-engine hooks

| File | Hook |
|---|---|
| `actor.h` | `fua_index`; `FActorIterator::Next`: an id at or below `kRefMax` yields the reference's actor, cycling with `NULL` as a TID's chain does; the handle table's declaration |
| `p_acs.cpp` | `SingleActorFromTID`; `PCD_FUA_ACTIVATORREF` (out of line, `ActivatorRefOf`, keeping the interpreter loop's code as it was); `fua_ActivatorRef`; `fua_IsRef`; `GivenTid` in `DoSpawn`, `LineAttack`'s puff and `PickActor`; `DLevelScript::FuaSpawnCall` around every spawning p-code and function, `FuaSpecial` for the line special p-codes, `NoteSpawned` in `DoSpawn` and for `LineAttack`'s puff, `fua_LastSpawned`, `fua_LastSpawnedCount`, `fua_SetPointer`, the script's `fua_spawned` in `PropagateMark` and `Serialize` |
| `p_acs.h` | `DLevelScript::fua_spawned`, `FuaSpawnCall`, `FuaSpecial`, `PropagateMark`; `PCD_FUA_ACTORINDEX` |
| `version.h` | SAVEVER 4582 |
| `p_mobj.cpp` (index) | `SerializeIndex` in `AActor::Serialize`, `ReleaseIndex` in `AActor::Destroy` |
| `g_level.cpp` | `RebuildIndex` after `G_FinishTravel` |
| `features/net-snapshot/capture.cpp` | `NoteSpawnRef` marks a routed copy before its flush; the flush's reasons through `ComputeCosTidRule`, an index among them; `snap_CaptureActor` captures `fua_index` |
| `features/net-snapshot/format.h`, `record.h` | the FUAINDEX group (wire v50, csnap v34), `FuaIndexOf` and `SetFuaIndex` in the state's padding |
| `features/net-snapshot/computation/interest_compute.cpp` | `ComputeTier` ranks an index record with the enters |
| `features/net-snapshot/report.cpp` | the `[snap]` cosmetic line counts reasons 4 and 5 |
| `features/net-snapshot/ghostactor.cpp` | `ghost_TakeTID` takes a wire TID in the reference range as 0 (`ComputeGivenTid`); `ghost_TakeIndex` in `ghost_TakeCarried`, through the `SetMirrorIndex` hook `actorindex.cpp` installs, for a new or remade mirror before its first script, and in the once-a-tic players loop for a watched player, who has no mirror |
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
| `features/effects/effects.cpp` | an effect holding a lasting handle stays an actor, as one with a TID does |
| `dthinker.cpp` | `acshandles::AtFirstTick` in `TickThinkers`, after the effect pool's turn: a temporary reference ends |
| `features/view-fog/viewfog.cpp` | a server refuses a reference as the fog's centre, which clients would resolve against their own handles (`ComputeFogRefRefused`) |
| `g_level.cpp` | `NewLevel` before `P_SetupLevel` |
| `p_acs.cpp` (net refs) | `fua_NamedExecuteRefs`, `fua_RefNetID`, `fua_NetIDRef` |
| `protocolspec/spec.misc.txt`, `network_enums.h` | `FuaACSScriptExecuteRefs` (SVC2 121) and `FuaPlayerBody` (SVC2 122), after 6a's `FuaPlayerWeaponJump` (120) |
| `cl_main.cpp` | their `Execute`; `client_StartSentScript`, the start `ACSScriptExecute` shares |
| `sv_commands.cpp` | `SendPlayerBody` in `SERVERCOMMANDS_SpawnPlayer` |
| `p_mobj.cpp` (net refs) | `NoteNewBody` in `P_TakeReservedNetID` |
| `features/net-snapshot/ghostactor.cpp` | `FuaACSScriptExecuteRefs` among the stand-in commands; `DeferUntilReady`, a waiting call's `ready`; `MirrorMayEnter`, `NetIDOf` |
| `features/net-snapshot/clienttrack.cpp` | `EnterInFlight`, a ref sent where the client's unacked frames hold the actor's enter |
| `features/net-snapshot/capture.cpp` (net refs) | `TakeRefNetID`, a routed copy sent before its flush taking its NetID (`ComputeCosTidExempt`, `ComputeCosRefTakesNetID`) |
| `features/net-snapshot/entities.cpp` | `GhostGenerationOf`, `GhostGeneration` |

## Tests

- `computation/*_test.cpp`: the reference range, net refs, the index table, pointer changes and the TID report.
- `fuactl scenarios actorrefs`, `spawnrefs`, `temprefs`, `actorindex`, `reftools`: single player; `temprefs` runs `FUA_TEMPREF`, with
  the effect pool and the game's random stream, and `reftools` runs `fua_SetPointer`, the
  data filters and `fua_tids`.
- `fuactl scenarios netcosref`, `netactorindex`, `netexecrefs`, `netreftools`: online at level 3, a late joiner included.
