# gameinfo-movespeed

GAMEINFO's `normforwardmove` and `normsidemove` (uzdoom@a1cc548af): a mod's walk and run speeds.

- They take effect: the turbo callback, which turns them into the moves a player sends, runs after
  GAMEINFO is read, as UZDoom's parse ends. It used to run only at startup, before any GAMEINFO.
- A new wad set starts from Doom's speeds again (`GI_ResetMoveSpeeds`), since our base MAPINFO does
  not set them as UZDoom's does.
- A server's anti-turbo kick allows the game's running moves, so a mod with faster speeds is not
  kicked as a turbo cheat (`ComputeTurboThreshold`).

`computation/movespeed_compute` holds `ComputeTierMove`, `ComputeTurboThreshold` and Doom's speeds.

## In-engine hooks

- `gi.cpp` `ParseGameInfo()`: calls the turbo callback at the block's end; `GI_ResetMoveSpeeds()`.
- `g_mapinfo.cpp` `G_ParseMapInfo()`: calls `GI_ResetMoveSpeeds()` before MAPINFO is read.
- `g_game.cpp`: the `turbo` callback and `TURBOTHRESHOLD`.
- `mcp_rpc.cpp` `sim.tic` reports `forwardmove` and `sidemove`.

## Tests

- `computation/movespeed_compute_test.cpp`.
- `tools/fuactl/scenarios/mapinfothings.mjs` reads the moves a GAMEINFO sets.
