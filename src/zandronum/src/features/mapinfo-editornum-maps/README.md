# mapinfo-editornum-maps

- **Keywords:** `DoomEdNums`, `SpawnNums`, `ConversationIDs` (top-level blocks)
- **Class:** PORTED
- **Upstream:** DoomEdNums uzdoom@15dbbc913 and uzdoom@9e5bf3812, SpawnNums uzdoom@2ec8e2c2a,
  ConversationIDs uzdoom@b6a4511dd

MAPINFO maps editor numbers, spawn numbers and Strife conversation IDs to actor classes. The class
names are stored while MAPINFO is read and resolved once DECORATE has defined every class, as UZDoom
does. A DECORATE editor number still overrides a MAPINFO one, which keeps Zandronum's own actors
working.

A DoomEdNums entry's tail (args, a special by name, `+` and `noskillflags`) is read as UZDoom reads
it; that part lives in `features/mapinfo-mapthings`.

## Code hooks (in-place)

- `src/zandronum/src/g_mapinfo.cpp` `ParseMapInfo()` sends each block to its parser.
- `src/zandronum/src/g_doomedmap.cpp` `ParseDoomEdNums()` and `InitActorNumsFromMapinfo()` fill
  `DoomEdMap`; the `dumpmapthings` command lists it.
- `src/zandronum/src/p_things.cpp` `ParseSpawnNums()`, `ParseConversationIDs()` and
  `InitSpawnablesFromMapinfo()` fill `SpawnableThings` and `StrifeTypes`.
- `src/zandronum/src/d_main.cpp` resolves both after the actors are defined.
- `src/zandronum/wadsrc/static/mapinfo/common.txt` holds the stock entries.
