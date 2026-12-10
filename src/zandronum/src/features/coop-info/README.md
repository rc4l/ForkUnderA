# features/coop-info

The co-op info (teammates' names, health, armour and weapons in the top corners) keeps listing the player's
teammates while their view goes through a scripted camera (`ChangeCamera` to a map spot, a monster, any actor
that is not a player). Zandronum asked the camera whether each player was a teammate, and a camera with no
player has no team, so the list went empty for as long as the camera was up.

- `computation/coopinfo_compute`: who judges (`ComputeCoopInfoJudge`): the camera when it is a player (the
  player's own body, or a spied-on player), else the console player's own body; and whether a player's entry
  is listed (`ComputeCoopInfoListed`), the console player's own entry never under a body's judgement, which
  `CheckLocalView` lets through for a monster camera. A spectating judge lists everybody, as before.
- Local only: nothing goes over the network. `cl_drawcoopinfo`, `sv_nocoopinfo` and
  `fua_SetHudHidden(FUA_HUD_COOPINFO)` still hide it under a camera.

## In-engine hooks

- `g_shared/st_hud.cpp`: `HUD_DrawCoopInfo` picks the judge once a frame and asks `ComputeCoopInfoListed` for
  each player in place of the camera's `IsTeammate` test.

## Tests

- `coopinfo_compute_test.cpp`: each judge and each listing rule.
- `tools/fuactl/scenarios/coopinfocamera.mjs`: in a co-op netgame, a client under a map-spot camera and under a
  monster camera lists its teammate alone, as it does with no camera; spying on the teammate is unchanged; the
  three switches still hide it.
