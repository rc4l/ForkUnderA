# savegame-snapshots

How a savegame names the maps of its level snapshots, visited levels and deferred ACS scripts. Since
save version 4513 (ours, `version.h`) each name is a full string; saves from 4507 through 4512 carry a
length byte and up to 255 bytes. One reader in `g_level.cpp` reads either form, so the four chunks that
hold map names cannot disagree on it again.

**Why:** the default level's snapshot (`DSNP_ID`, written for a map with no MAPINFO entry) kept the old
fixed-width reader when the other chunks moved to full strings, so a save made on such a map could not
be loaded ("Expected to extract a compressed file"). Scenario `savenomapinfo` covers it.

## Files (this folder)

- `computation/snapnames_compute.{h,cpp}` — `zx::ComputeSnapshotNamesAreStrings`, whether a save of a
  given version names its maps as full strings (`zx::kSnapshotNameStringVersion`).
- `computation/snapnames_compute_test.cpp` — its tests.

## In-engine hooks

- `g_level.cpp` `ReadSnapshotMapName`: the one reader, called by `G_ReadSnapshots` for the `SNAP_ID`,
  `DSNP_ID` and `VIST_ID` chunks and by `P_ReadACSDefereds` for `ACSD_ID`. The writers
  (`writeSnapShot`, `G_WriteSnapshots`, `P_WriteACSDefereds`) are unchanged.
