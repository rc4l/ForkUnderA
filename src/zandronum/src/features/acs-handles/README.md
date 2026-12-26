# features/acs-handles

ACS actor handles: an actor named by an `int` rather than a TID, `fua_` functions 24020-24023, and
the per-actor values kept with each slot, 24032-24035. Modder references:
[`Actor_handles.html`](../../../../../docs/modding/acs/Actor_handles.html) and
[`Actor_data.html`](../../../../../docs/modding/acs/Actor_data.html).

| Bits | Field |
|---|---|
| 31 | always 0, so handles are positive and 0 means no actor; scripts see each one negated, as an actor reference ([`actor-refs`](../actor-refs/README.md)) |
| 30 | always 1, so every reference is at or below `kRefMax` (-2^30, `FUA_REF_MAX`) and the negative TIDs above it stay TIDs |
| 29-19 | generation (11 bits) |
| 18-0 | slot (19 bits, 524,287 slots; slot 0 is never used) |

- A slot is given the first time a script asks about an actor and kept in `AActor::fua_handleSlot`.
- A temporary slot (`FUA_TEMPREF`, [`actor-refs`](../actor-refs/README.md)) is released at its actor's first tick, unless something
  asks for the handle first (`KeepRef`). The table counts them, so a tic with none costs `TickThinkers` one test an actor.
- Destroying the actor bumps the slot's generation and queues it; freed slots are reused oldest first.
  A slot whose generation reaches 2047 retires instead, so no generation repeats and a stale handle can
  never name a newer actor. The table grants 2^30 handles in all.
- The table belongs to the machine, not the level: a server's scripts and a client's `CLIENTSIDE`
  scripts each use their own, and nothing is sent. Scripts name actors across machines by net ID.
- Below level 3 no handle names a client's snapshot mirror (`NETFL_MIRROR`): asked for one,
  `HandleFor` gives the handle of the hidden legacy actor it draws
  (`netsnapshot::ActorBehindMirror`). A mirror that stands in for its actor
  (`netsnapshot::MirrorStandsIn`, no legacy actor holding its id, as at level 3) is named itself,
  and its handle goes stale when the server removes the actor and the mirror is destroyed.
- When the table starts over, every mirror forgets its slot too (`ForgetSlots`, through
  `netsnapshot::MirrorCount` and `MirrorAt`), since mirrors sit in `STAT_INFO` where the thinker
  walk never looks. A mirror survives a map reset when its actor does, and the slot it kept would
  name whatever actor the new table gives it to next (`netresetslots`).
- Leaving a map destroys its actors, so their handles go stale and carried handles read 0; generations
  keep running across map changes. A new game, where `P_ClearACSVars(true)` clears world and global
  variables, starts the table over, and so does a map reset with `compat_resetglobalvarsonmapreset`.
- Leaving a hub map for another of its hub parks its actors' slots (`G_SnapshotLevel`, then the level's
  actors are destroyed); a player's pawn and its inventory travel and stay live. Coming back, each
  actor rebuilt from the snapshot claims its slot again. `G_ClearSnapshots` releases every parked slot.
- With no free slot left, the least recently visited hub map's parked slots are released first, with a
  warning; with none parked, a request returns 0 with an error.
- Savegames keep the table in a chunk (`fhNd`) of their own, read before the level is rebuilt so its
  actors can claim their slots; map keys are saved as names, since name numbers change between runs.
  Actors save their slot from SAVEVER 4533.
- A slot holds up to 64 key/value pairs (`kMaxDataKeys`), keys as name numbers. Releasing the slot clears
  them; parking keeps them; the 65th key is refused with one warning a map. The chunk's version 2 saves
  them with their keys as names; a version 1 chunk loads without values.
- DECORATE reaches the same store through `features/decorate-methods`' `fua_SetActorData`, `fua_GetActorData`,
  `fua_HasActorData` and `fua_ClearActorData`, which pass a key's name number resolved when DECORATE loads
  (`SetActorDataByName` and the rest), so a call looks up no string. ACS's functions wrap the same entries.
  Key 0 (`'None'`) names no key: it is never stored or read, and clearing it clears every key, as ACS's left-out
  key does. A key ACS names that the name table lacks clears nothing.
- Reads and writes alike go to the actor a mirror draws (`Holder`), as `HandleFor` names it, so a mirror never
  keeps data of its own.
- A class's synced keys (`features/actor-sync`) are ordinary pairs with marks beside them in the slot: which
  are set, which aren't zero and whether any changed. The store keeps room for them among the 64, refuses a
  client's change to one on a copy of the server's actor with one warning a map, and is what the snapshot
  reads and gives them through (`actorsync::SetStore`). Marks are not saved: `SerializeActor` finds them again.

## Hooks

- `actor.h`: `AActor::fua_handleSlot`.
- `dthinker.cpp`: `AtFirstTick` in `TickThinkers`, for temporary slots.
- `p_mobj.cpp`: `AActor::Destroy` releases the slot, `AActor::Serialize` saves and claims it.
- `g_level.cpp`: `ParkLevel` after a hub map's snapshot, `EnterLevel` after a level loads.
- `g_mapinfo.cpp`: `G_ClearSnapshots` releases the parked slots.
- `features/net-snapshot`: `ActorBehindMirror`, the actor a mirror draws, and `MirrorStandsIn`;
  `MirrorCount` and `MirrorAt` in `ForgetSlots`.
- `g_game.cpp`: the savegame chunk, and `FinishLoad` after the level is rebuilt.
- `p_acs.cpp`: the eight functions, and `P_ClearACSVars(true)` resetting the table, after which a client's mirrors
  take their synced keys again (`GiveMirrorsSyncKeys`).
- `version.h`: SAVEVER 4533.
- `features/acs-argcount`: each function's minimum argument count.

## Tests

- `computation/handles_compute_test.cpp`: encoding, reuse order, retirement, capacity, parking, the
  release-oldest valve, reset, the savegame chunk with damaged inputs, and the values: the 64-key cap,
  their life with the slot, their keys remapped on load, key 0, version 1 chunks, and the synced keys' room and marks.
- `fuactl scenarios acsactordata`: setting, reading in any case, defaults, a handle as a value, clearing,
  the 64-key cap's single warning, a removed actor's values not reaching its slot's next actor, and a
  savegame round trip; keys DECORATE writes read in ACS in other letter case and the other way round, one of
  them kept through the savegame.
- `fuactl scenarios netacsactordata` also reads DECORATE's writes on each machine: a plain actor's state writes on
  the server alone, a `+CLIENTSIDEONLY` actor's on its client, and a player's weapon on the server and every
  client, an observer's too.
- `fuactl scenarios netacsactordata`: the first step as CLIENTSIDE copies on the player's client and an
  observer, then on the server, each machine with its own store; a value only the server sets never reaches a
  client or a late joiner, and a barrel the server removes takes each client's values along
  (`fua_debug_netdrop=58` fails it).
- `fuactl scenarios acshandles`: getting, checking, pointers, the activator, a removed actor's slot reused
  one generation on, a savegame round trip, a map change and a new game.
- `fuactl scenarios acshandleshub`: three maps in a hub cluster, eight round trips with the table's counts
  steady and a value on the kept actor coming back each time, a removed actor staying stale, and leaving the hub freeing every parked slot. It fails with
  `ParkLevel` taken out.
- `fuactl scenarios netacshandles`: a server sends a net ID to a clientside script, which takes its own
  handle, on the player's client and a late joiner; its copies configs run `acshandles`' first step on
  the server, the player's client, an observer and a late joiner, then a barrel the server removes leaves
  each client's handle to it stale (`fua_debug_netdrop=58`, the removal unsent, fails them).
- `fua_handles` (dev mode) prints the table's slots by state.
