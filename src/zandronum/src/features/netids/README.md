# netids

Network ids found in a bitmap. `IDList::getNewID` used to look for the next free id by walking the
table one entry at a time. When the table is full, every spawn walks all 65,535 entries and finds
none. That happens on nuts.wad with Complex Doom, which reaches 70,000 actors, and there the walk was
44% of the game thread.

`IDList` now keeps which ids are free in a bitmap, its only record of that, in place of a flag on each
entry. The search reads a 64-bit word at a time and returns the same id the walk did, in the same order.

## The id freed last, again at once (dev)

`fua_dev_reusenetids`, a dev-mode setting, makes `getNewID` hand out the id freed last ahead of the
search, once, where it is still free and above the player range (`ComputeReusedId`). An id
otherwise comes round only after every other free one, so a reference that outlives its actor
never meets a new one under its id; the setting makes that the next spawn, which netmissilerules'
reused lane needs (B.11, Phase 6 step 4c).

## Generations

`IDList` keeps a generation byte for each id beside the bitmap, which `freeID` moves on for an id
past the player range, so a reference that carries it names the occupant it meant. A player's
reserved id keeps its own: its bodies are one occupant. The snapshot carries it (B.11, Phase 6
step 4c, `docs/net-snapshot/design.md` 3.1).

## Files (this folder)

- `computation/netidsearch_compute.{h,cpp}`: `ComputeMarkId`, `ComputeIdFree`,
  `ComputeNextFreeId` and `ComputeReusedId`.
- `computation/netidsearch_compute_test.cpp`: their tests, including a check against the old walk on
  random tables.

## In-place engine edits

- `actor.h`: `IDList` holds the bitmap `_freeBits` in place of each entry's `bFree`, sized by `kIdCount`;
  `freeID` marks the id free, keeps it as `_lastFreed` and moves a dynamic id's `_generation`,
  `generation` reads that, and `findPointerByID` reads the bitmap.
- `p_mobj.cpp`: `IDList::useID` reads and marks the id, and `IDList::getNewID` takes the next free id from
  `ComputeNextFreeId`, or with `fua_dev_reusenetids` on the one `ComputeReusedId` gives, and
  `clear` leaves none freed last.
