# features/actor-sync

Synced actor data: the actor-data keys (`features/acs-handles`) a mod's `FUASYNC` lump declares for a class,
which the server owns and every client's copy of the actor carries, one made late included. Asked for by DnD
(`.claude/specs/fua-synced-actor-data.md`, reviewed by the netcode author) for elite traits and pet owners, which
a late joiner never got. Modder docs: `docs/modding/lumps/FUASYNC.html`.

- **Declared, not flagged:** `LoadDeclarations` reads every `FUASYNC` lump once the actor classes are loaded and
  gives each class its parent's keys and then its own, `kMaxSyncKeys` (8) at most (`FActorInfo::FuaSyncKeys`).
  A key is its place in that list on the wire, so the lump is authenticated. Nothing about syncing is saved.
- **Warned of at load, once each:** a block it cannot read (with its line), a class that doesn't exist, keys past
  the cap, a player class and a `+SERVERSIDEONLY` one (neither syncs), and a `+CLIENTSIDEONLY` or `+NONETID` class,
  whose flags are taken off its defaults so that it has a NetID to tell its keys by. A subclass that inherits its keys
  is treated the same.
- **Values stay in the handle table.** `Store` is what the snapshot asks: a slot's marks, its values, and giving a
  copy the server's. `features/acs-handles` installs it, as that module already includes the snapshot's header.
- **Wire:** the entity record's `SNAPGRP_SYNCKEYS` ([format.md](../../../../../docs/net-snapshot/format.md)). The
  acked state holds two masks and a generation for each id (`ComputeSyncGeneration`), and the writer reads the values
  as it writes. A class with no keys sends nothing, and an actor with no handle slot is not looked at.
- **Client:** the ghost table keeps what it was told by NetID, outside the handle slot, and a mirror takes it as it is
  made, before its `ClientSetup`, at each change, and after a handle table reset.
- **Not promised:** the order of a change against a `CLIENTSIDE` script the server starts, nor how soon it arrives.
- **Values go as plain numbers:** a reference or handle in one means nothing on a client, or names another actor, so a mod stores
  `fua_RefNetID` (`features/actor-refs`) and the modder page warns of it.
- Snapshot level 3 only. Players have no mirror of their own to give keys to, so theirs are not synced.

## Hooks

- `thingdef/thingdef.cpp` `LoadActors`: `LoadDeclarations`.
- `info.h`: `FActorInfo::FuaSyncKeys`.
- `network.cpp`: `FUASYNC` among the authenticated lumps.
- `features/acs-handles`: the store, the reserved room and the refused client writes.
- `features/net-snapshot`: `capture.cpp` (`snap_CaptureSyncKeys`, `CapturedSyncValues`, the cosmetic classifier),
  `clienttrack.cpp`, `entities.cpp` (`clent_TakeSyncKeys`) and `ghostactor.cpp` (`ghost_GiveSyncKeys`).

## Tests

- `computation/actorsync_compute_test.cpp`, and the synced keys' cases in `handles_compute_test.cpp` and
  `format_test.cpp`.
- `fuactl scenarios netsyncrefs`: a net reference in a synced key names the same actor on every client, a late joiner's too, and nothing
  once it is gone, where the server's plain reference never names it.
- `fuactl scenarios netsyncdata`: offline with a savegame, then at level 3 a client there at the spawn, a late joiner,
  a reconnected one and remade mirrors, 300 actors changing their keys in one tic, 20% loss each way, a map reset, a
  client's refused writes and a full copy, a would-be cosmetic class, a player's pawn, each load-time warning, and a
  client whose lump differs.
