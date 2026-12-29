# ID24 finale

ID24's (Legacy of Rust's) finale lumps, which UMAPINFO's `endfinale` names, after the ID24 specification with Woof!'s cast call as the
reference where the spec leaves gaps. UZDoom has none of it.

- **Reading** (`ComputeFinaleRead`): JSON of type `finale` and version 1. A missing music or background, an unknown type, a bunny or
  cast roll call on a finale of another type, a bunny with no `stitchimage`, and a cast member without alive or death frames all refuse
  the lump. The map's exit then falls back to its end picture or next map, with the reason in red. The cast list is read from
  `castanims` (Legacy of Rust's and Woof's spelling), or else from `castmembers` (the spec's).
- **Art** (type 0): the background with the music looping, until a key.
- **Bunny** (type 1): the stitched image scrolls off onto the background, with Doom's timing (230 tics' wait, 640 to scroll, 1130 in
  all). The overlay pictures then play at `overlayx`, `overlayy`: the first for 50 tics, each later one for 5 tics with
  `overlaysound`. The mask's `%d` or `%i` takes each picture's number, from 0. The music plays once unless `musicloops` says otherwise.
- **Cast call** (type 2): each member walks on with its `alertsound`. Its alive frames loop until a key, then its death frames play once
  and the next member follows. Each frame shows for its duration in seconds as tics (truncated, at least one, as in Woof), with its
  sound and mirroring. The name is the language string the mnemonic names, or the mnemonic itself. After the last member the call
  starts over, as Doom's does.
- **Sounds** are DeHackEd numbers (`DEH_SoundForNumber`): DEHSUPP's table, and past it the placeholder a DSDHacked `[SOUNDS]` line
  names, as Legacy of Rust's 705 and up are.
- **donextmap**: the finale plays after the exit's text and before the next map (the map's `next`, else MAPINFO's). It plays only on the
  normal exit of a single-player game, since Woof skips it on the secret exit and netgames play no end sequences. The bunny's last
  picture waits for a key. Without donextmap the finale ends the game, in place of `endpic`, `endbunny` or `endcast`. A server, which plays
  no end sequence, goes on to the first episode's map.
- **Not supported**: a frame's `tranmap` and `translation`, which Legacy of Rust does not use.

`fua_finale` prints the screen on show, its background, a cast member's state and frame or an overlay, and the last sound played. It is
a dev-mode tool. The `id24xfinale` scenario judges all of it, ours only.

## In-engine hooks

- `features/umapinfo`: the `endfinale` key, `finaleNextMap`, `ComputeUMapExit`, and `LoadFinale` and `SetEnding` in `umapinfo.cpp`.
- `g_level.h`, `g_mapinfo.cpp`: `level_info_t::NextMapFinale` and its reset.
- `g_level.cpp`: `G_WorldDone` passes a donextmap finale (`ComputeNextMapFinalePlays`) as the sequence after the exit's text, unless `CHANGELEVEL_NOFINALE` is set.
- `intermission/intermission_parse.cpp`: `ReplaceIntermission` exported, and `F_StartFinale` links and starts a sequence that does not
  end the game.
- `intermission/intermission.h`: `ReplaceIntermission`, and `DIntermissionController::GetScreen` for `fua_finale`.
- `d_dehacked.cpp`, `d_dehacked.h`: `DEH_SoundForNumber`, and `ReadDehSuppNames` shared with `LoadDehSupp`.
- `features/json/computation/jsonread_compute`: `ComputeJsonBool`, `ComputeJsonHasNumber`, `ComputeJsonAbsent`, `ComputeJsonLumpData`,
  shared with `features/id24-skydefs`.
- `CMakeLists.txt`: `finale.cpp` in the engine's list.
