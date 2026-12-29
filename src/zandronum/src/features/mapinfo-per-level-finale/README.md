# mapinfo-per-level-finale

Ports the per-level finale MAPINFO keywords from UZDoom.

- **Keywords:** `exittext`, `textflat`, `textpic`, `textmusic`
- **Class:** PORTABLE (real behavior)
- **Upstream:** uzdoom@49b77f3a1 (keyed form as in uzdoom@62afe5f0a9)

## Behavior

The base engine only had cluster-level finale text (`ExitText`/`EnterText` on `cluster_info_t`). These keywords
give a map its own text screens, keyed by the exit they follow, and taking precedence over the clusters' texts:

- `exittext = "<key>", "text"` (or `lookup, "NAME"`): the text.
- `textflat = "<key>", "FLAT"` / `textpic = "<key>", "PIC"`: the backdrop, tiled or full screen.
- `textmusic = "<key>", "MUSIC"[, order]`: the music.

`<key>` is `normal` (the normal exit), `secret` (the secret exit) or the name of the map the level leads to.
Whatever a map leaves unset falls back to GAMEINFO's finale music and flat, as UZDoom has it. UMAPINFO's
`intertext`, `intertextsecret`, `interbackdrop` and `intermusic` fill the `normal` and `secret` entries
(features/umapinfo).

A level's end looks up its exit's key (`secret` after `G_SecretExitLevel`, `normal` after `G_ExitLevel`), then
the next map's name. An entry it finds decides alone: its text plays, or, when it has none (UMAPINFO's
`intertext = clear`), no text plays. Otherwise the clusters' texts play as before, between clusters or with
`needclustertext`, unless `noclustertext`. An ending (an end sequence next) looks up its exit's key only, and
still plays its end sequence when its texts are turned off. Text screens between levels play in single player
only, as the clusters' do.

A `ChangeLevel` with `CHANGELEVEL_NOFINALE` (`1 << 30`, ours) shows none of these texts, forced ones included, nor the ID24
finale of the map being left. The check comes after the ending's, which ignores the flag, and before the map entry's.
The `nofinale` scenario covers it, and `id24xfinale` the ID24 finale.

Before 2026-12-01 these keywords took the text alone (`exittext = "text"`) and applied to any exit; UZDoom's
keyed form replaced that.

## Code hooks (in-place)

- `src/zandronum/src/g_level.h`: `FExitText`, `level_info_t::ExitMapTexts`, the `FMapInfoParser::ParseExit*`
  methods, and `LEVEL3_EXITNORMALUSED` / `LEVEL3_EXITSECRETUSED`.
- `src/zandronum/src/g_mapinfo.cpp`: `level_info_t::Reset()` clears the texts; `ParseExitText`, `ParseExitMusic`,
  `ParseExitBackdrop` and the four `DEFINE_MAP_OPTION` handlers.
- `src/zandronum/src/g_level.cpp`: `G_ExitLevel` / `G_SecretExitLevel` mark the exit taken; `G_FindExitText`
  and `G_WorldDone` choose the screen, `G_WorldDone` reading `CHANGELEVEL_NOFINALE` from the exit's change flags.

## Computation

`computation/exittext_compute`: `ComputeExitTextKeys` (the keys a level's end looks up, in order) and
`ComputeFinaleSource` (map text, cluster enter text, cluster exit text or none), with tests beside them.
