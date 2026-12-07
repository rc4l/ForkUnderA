# mapinfo-mapthings

Which map things MAPINFO lets spawn, and with what, as UZDoom decides it.

- **DoomEdNums tails** (uzdoom@3300817d65, @bd95c5eadf, @050acc9271): after the class an entry takes
  up to five args in order, or a special by name and its args, which replace the map thing's special
  and args. `+` after an arg defines only the args before it, so the stock ambient sounds
  (`AmbientSound, 1, +`) keep the map's volume and distances. `noskillflags` first spawns the thing on
  every skill, whatever its skill bits.
- **Game-type filter** (uzdoom@afcd38907c): a single-player skill with `SpawnMulti` also spawns the
  cooperative things, and one with `SpawnMultiCoopOnly` spawns only them. Deathmatch, cooperative and
  Zandronum's `ZADF_COOP_SP_ACTOR_SPAWN` keep their filters.

`computation/mapthings_compute` holds both: `ComputeDoomEdTail` reads an entry's tail,
`ComputeSpawnsOnSkill` applies `noskillflags`, and `ComputeGameTypeMask` picks the `MTF_` bits.

## In-engine hooks

- `g_doomedmap.cpp` `ParseDoomEdNums()`: collects an entry's tail and resolves its special;
  `InitActorNumsFromMapinfo()` copies the args, `ArgsDefined` and `NoSkillFlags` into `DoomEdMap`.
- `info.h` `FDoomEdEntry`: `ArgsDefined` and `NoSkillFlags`.
- `p_mobj.cpp` `P_SpawnMapThing`: copies only the defined args, and lets a `noskillflags` entry past
  the skill filter.
- `p_setup.cpp`: the game-type filter, after the map's things spawn, asks `ComputeGameTypeMask`.
- `g_level.h`, `g_skill.cpp`: the `SpawnMultiCoopOnly` skill flag and `SKILLP_SpawnMultiCoopOnly`.
- `wadsrc/static/mapinfo/common.txt`: the ambient sounds 14001-14064 as `AmbientSound, N, +`.

## Tests

- `computation/mapthings_compute_test.cpp`.
- `tools/fuactl/scenarios/mapinfothings.mjs` (offline, `--uzdoom` for UZDoom's side): DoomEdNums
  probes log their special and args, MAP02 is played on three skills, and `compat_soundcutoff`,
  `brightfog` and the GAMEINFO speeds are checked on our side.
