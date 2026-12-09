# umapinfo

UMAPINFO, the source-port-neutral map info lump that MBF21-era wads ship, read as UZDoom reads it
(uzdoom@6389b6b91 and its fixes, gamedata/umapinfo.cpp at uzdoom@62afe5f0a9).

## Behavior

A wad's `UMAPINFO` is read beside MAPINFO and ZMAPINFO, unless the same wad has a MAPINFO or ZMAPINFO, which
override it. Its map blocks wait until the next MAPINFO lump (or the end of the list) and are then applied over
the level infos, so they build on the base game's settings; a map no MAPINFO defined starts from the game's
defaults. A later block for the same map replaces an earlier one whole. `episode` lines take effect as the lump
is read, in order. A malformed lump stops start-up with the line and reason, as a malformed MAPINFO does.

| Key | Effect |
|---|---|
| `levelname`, `author`, `label` | Level name (dropping the title patch), intermission author, automap/HUD label (`clear` for none) |
| `levelpic` | Title patch |
| `next`, `nextsecret` | Exits |
| `endpic`, `endcast`, `endbunny`, `endgame` | Endings; any end key clears both exits, and `endgame = true` only clears them, as UZDoom has it |
| `music`, `skytexture`, `partime`, `exitpic`, `enterpic`, `nointermission` | As their MAPINFO counterparts |
| `exitanim`, `enteranim` | ID24 interlevel lumps for the tally and the entering screen (features/mapinfo-id24-interlevel) |
| `endfinale` | An ID24 finale lump played in place of the ending, or before `next` with its `donextmap` (features/id24-finale) |
| `intertext`, `intertextsecret`, `interbackdrop`, `intermusic` | The `normal` and `secret` exit texts (features/mapinfo-per-level-finale); `clear` turns a text off |
| `episode` | Adds or replaces the episode this map starts; `clear` empties the list |
| `bossaction` | Replaces the map's boss actions with Doom-format specials run when the last of a class dies; `clear` removes them |
| `jumping`, `crouching`, `freeaim` | `allow`, `disallow` or `require` |

A UMAPINFO map ignores the clusters' texts unless MAPINFO's `needclustertext` asks for them. A map only UMAPINFO
defines keeps its name's ID24 number (MAPxx's xx, ExMy's y) for the interlevel's conditions. A server, which plays no end sequences, sends an ending to the first
episode's map instead. Unknown keys are skipped with their values.

## Code hooks (in-place)

- `g_mapinfo.cpp` `G_ParseMapInfo`: reads `UMAPINFO` lumps (`ParseUMapInfo`) and commits them (`CommitUMapInfo`)
  before each MAPINFO and at the end; `DEFINE_MAP_OPTION(label)`.
- `g_level.h`: `level_info_t::MapLabel`.
- `g_shared/shared_sbar.cpp` `ST_FormatMapName`: the label before the level name.
- `p_enemy.cpp` `A_BossDeath`: a special with bit 30 set is a Doom-format one, translated by `P_TranslateLineDef`
  when it runs (uzdoom@c8cd11422).
- `intermission/intermission_parse.cpp`: `MakeEndPic`, shared with MAPINFO's `endpic`.

## Files

- `umapinfo.cpp/.h`: the glue: reads the lump, applies episodes, commits blocks to `wadlevelinfos`, the
  interlevel lumps and a new map's ID24 number among them.
- `computation/umapinfo_compute`: the parser (FScanner's tokens and strbin's escapes), merging, and the commit's
  decisions (lump override, kept boss actions, intertext, endings, player-action flags).
- `computation/maplabel_compute`: `ComputeMapNamePrefix`, the label or lump name before a level's name.

## Tests

- Unit: `umapinfo_compute_test.cpp`, `maplabel_compute_test.cpp`.
- Engine: `tools/fuactl/scenarios/umapinfo.mjs` (names, a map only UMAPINFO defines, the secret exit, a boss
  action's exit); `--uzdoom` runs the same steps in UZDoom.
