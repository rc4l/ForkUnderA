# mapinfo-id24-interlevel

ID24's interlevel lumps: a JSON lump a map names with `exitanim` (the tally) or `enteranim` (the entering screen),
drawn in place of `exitpic`/`enterpic` and the old `$` intermission scripts. Ported from uzdoom@e88d91289, with
the level numbers of uzdoom@61123d8cd. Legacy of Rust's `XWINTER0`/`XWINTER1` are the reference content.

## Behavior

A lump has `"type": "interlevel"` and a `data` object with `music`, `backgroundimage` and `layers`. Each layer
has `conditions` and `anims`; each anim an `x`, `y`, `conditions` and `frames`; each frame an `image`, a `type`
and a `duration`/`maxduration` in seconds (rounded to tics, at least one when above zero).

- Frame types: 1 stays for good, 2 for its duration, 4 for a random time between its two durations; 0x1000 on the
  first frame starts the anim anywhere in it.
- Conditions: 1 the map's number is above the parameter, 2 equal to it, 3 the map numbered by the parameter was
  visited, 4 the map is no secret map, 5 some secret map was visited, 6 the tally, 7 the entering screen. The map
  is the next one on the entering screen and the one left on the tally.
- The lump's music plays in place of the intermission music.
- A lump that cannot be read, or that names music or a picture no wad has, prints why in red and falls back to the
  map's pictures for the rest of the game, as UZDoom does.

### Where it differs from UZDoom

- A map's number is its ID24 number: MAPxx's xx and ExMy's y, or its `levelnum` once MAPINFO gives one. UZDoom
  numbers UMAPINFO maps by their order in the lump, which breaks ID24 v1.2's lumps.
- Condition 1 is "greater than", where UZDoom compares for inequality.
- Condition 3 asks for a map by the same number as conditions 1 and 2, within the map's episode for ExMy. UZDoom
  looks the number up as a `levelnum`, which numbers E2M1 as 11.
- A lump without `data` or an anim without `frames` is refused, where UZDoom draws nothing or crashes.

## Code hooks (in-place)

- `wi_stuff.cpp`: `WI_LoadBackground` loads the lump first; `WI_updateAnimatedBack` moves its anims;
  `WI_drawBackground` draws its background whole (never tiled) and its anims; `WI_Ticker` plays its music.
- `g_level.h`: `level_info_t::EnterAnim`, `ExitAnim`, `id24_levelnum`, `LEVEL3_SECRET`, `SecretLevelVisited`.
- `g_mapinfo.cpp`: `DEFINE_MAP_OPTION(exitanim)` and `(enteranim)`; `GetDefaultLevelNum` gives E1M10 and up no
  number; `ParseMapHeader` sets the ID24 number, `levelnum` clears it; `G_ParseMapInfo` marks secret maps.
- `features/umapinfo/umapinfo.cpp`: `exitanim`, `enteranim` and a new map's ID24 number.

## Files

- `interlevel.cpp/.h`: the glue: reads the lump, finds its music and pictures, ticks and draws it, and the
  dev-mode `fua_interlevel`, which prints the lump on screen and each anim's frame the last draw showed.
- `computation/interlevel_compute`: the lump's reader (on `features/json`'s), the conditions, the frame timing,
  and the ID24 numbers.

## Tests

- Unit: `interlevel_compute_test.cpp`.
- Engine: `tools/fuactl/scenarios/id24interlevel.mjs` (a UMAPINFO map's tally and its next map's entering screen,
  each anim by its conditions, a blink that moves, the lump's music, and a lump naming a missing picture).
