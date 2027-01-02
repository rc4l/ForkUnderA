# iwad-startup

Which IWAD a launch starts, how far it searches for it, and whether the IWAD dialog asks.

- A launch that knows its IWAD looks for that one only and opens no other once it is found: one named by
  `-iwad` (a server join and most launchers do) or a mod's `GAMEINFO`, or the saved pick when `queryiwad` is off
  and `queryiwad_key` is not held. An IWAD that needs another (Deathkings on Hexen) has that one looked for too.
- A restart that names no IWAD runs the one already running.
- Everything is searched only to fill the dialog, or when the known IWAD is not found.
- The shipped Freedoom alone (Phase 1 and 2, FreeDM) is one choice: Phase 2 starts, or the player's saved
  pick, without a dialog.
- With an IWAD of the player's own as well (doom2.wad beside Freedoom), the dialog asks as `queryiwad`
  says, preselecting the saved pick.
- When everything is searched, an own IWAD new since the last pick (`fua_iwads_seen`) is offered once, and
  preselected over a saved Freedoom pick. A Freedoom pick made while doom2.wad was listed sticks.
- A game under a name of its own is found in the same folders: an `.iwad`, `.ipk3` or `.ipk7` whose `IWADINFO`
  says what it is, or a `.wad` marked as an IWAD that has a palette. HOST > NEW lists the same ones as games, not mods.
- A file's own `IWADINFO` may hold settings only another port has, which are skipped.
- `$PROGDIR` is in both search lists on every platform (Linux's defaults lacked it), and on case-sensitive
  disks a `DOOM2.WAD` answers for `doom2.wad`.

## Files

- `computation/iwadstartup_compute.{h,cpp}`: `ComputeSavedIwadSlots`, `ComputeFirstIwadMatch`, `ComputeIwadStartup`, `ComputeIwadSeenList`,
  `ComputeIsFreedoomIwad`, `ComputeFindNameIgnoringCase`; `computation/iwadstartup_compute_test.cpp`.
- `zx_gamefiles.{h,cpp}`: lists the folders' own-named games, for the dialog at once and for HOST > NEW on a worker;
  `computation/gamefile_compute.{h,cpp}`: `ComputeIwadDirectory`, `ComputeHasPalette`.
- Scenarios `iwadsearch` and `gamefiles`.

## In-place engine edits

- `d_iwad.cpp`: `fua_iwads_seen`; `IdentifyVersion` asks `FindOneIwad`, then `ComputeIwadStartup`; `FIwadFolder` lists a folder
  for a name in another case off Windows; `CheckGameFiles` adds the own-named games when everything is searched.
- `features/wad-download/zx_wadsearch.cpp`: `RegisterKnownWadDirectories` adds `$PROGDIR`.
